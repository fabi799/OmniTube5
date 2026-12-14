#include "ai/LocalComputeService.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <thread>
#include <vector>

#if JUCE_WINDOWS
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace omnitube::ai
{
namespace
{
#if JUCE_WINDOWS
struct ScopedWinHandle
{
    HANDLE h = nullptr;
    ScopedWinHandle() = default;
    explicit ScopedWinHandle(HANDLE handle) : h(handle) {}
    ~ScopedWinHandle() { reset(); }
    ScopedWinHandle(const ScopedWinHandle&) = delete;
    ScopedWinHandle& operator=(const ScopedWinHandle&) = delete;
    void reset(HANDLE newHandle = nullptr) noexcept
    {
        if (h != nullptr && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        h = newHandle;
    }
    [[nodiscard]] bool valid() const noexcept { return h != nullptr && h != INVALID_HANDLE_VALUE; }
};

// Properly quotes a single Win32 CommandLineToArgvW argument (zero shell interpretation).
std::wstring quoteWin32Arg(const juce::String& arg)
{
    const std::wstring w(arg.toWideCharPointer());
    if (w.empty())
        return L"\"\"";
    if (w.find_first_of(L" \t\n\v\"") == std::wstring::npos)
        return w;

    std::wstring out = L"\"";
    size_t backslashes = 0;
    for (wchar_t c : w)
    {
        if (c == L'\\')
        {
            ++backslashes;
        }
        else if (c == L'"')
        {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
            backslashes = 0;
        }
        else
        {
            out.append(backslashes, L'\\');
            out.push_back(c);
            backslashes = 0;
        }
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

bool writeAllToPipe(HANDLE pipe, const std::string& data) noexcept
{
    size_t writtenTotal = 0;
    while (writtenTotal < data.size())
    {
        DWORD written = 0;
        const DWORD chunk = static_cast<DWORD>(std::min<size_t>(data.size() - writtenTotal, 65536));
        if (!WriteFile(pipe, data.data() + writtenTotal, chunk, &written, nullptr) || written == 0)
            return false;
        writtenTotal += written;
    }
    return true;
}
#endif

juce::String sanitizeJobId(const juce::String& raw)
{
    juce::String out;
    for (int i = 0; i < raw.length() && out.length() < 48; ++i)
    {
        const auto c = raw[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_')
            out += c;
    }
    return out.isEmpty() ? ("job_" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64())) : out;
}
} // namespace

LocalComputeService::~LocalComputeService() = default;

void LocalComputeService::setWorkerCommand(const juce::File& executable, const juce::StringArray& prefixArgs)
{
    workerExecutable = executable;
    workerPrefixArgs = prefixArgs;
}

void LocalComputeService::setAudioBusyCallback(std::function<bool()> callback)
{
    std::lock_guard<std::mutex> lock(callbackMutex);
    audioBusyCallback = std::move(callback);
}

juce::String LocalComputeService::jobTypeToString(ComputeJobType type)
{
    switch (type)
    {
        case ComputeJobType::probeHardware:  return "probeHardware";
        case ComputeJobType::stemSeparation: return "stemSeparation";
        case ComputeJobType::audioAlignment: return "audioAlignment";
        case ComputeJobType::pitchEval:      return "pitchEval";
        case ComputeJobType::audioToTab:     return "audioToTab";
    }
    return "probeHardware";
}

juce::String LocalComputeService::devicePrefToString(ComputeDevicePreference pref)
{
    switch (pref)
    {
        case ComputeDevicePreference::autoBest: return "auto";
        case ComputeDevicePreference::gpuOnly:  return "gpu";
        case ComputeDevicePreference::cpuOnly:  return "cpu";
    }
    return "auto";
}

juce::String LocalComputeService::stateToString(ComputeJobState state)
{
    switch (state)
    {
        case ComputeJobState::queued:       return "queued";
        case ComputeJobState::initializing: return "initializing";
        case ComputeJobState::running:      return "running";
        case ComputeJobState::progress:     return "progress";
        case ComputeJobState::completed:    return "completed";
        case ComputeJobState::cancelled:    return "cancelled";
        case ComputeJobState::failed:       return "failed";
    }
    return "failed";
}

ComputeJobState LocalComputeService::stateFromString(const juce::String& str)
{
    const auto s = str.trim().toLowerCase();
    if (s == "queued")       return ComputeJobState::queued;
    if (s == "initializing") return ComputeJobState::initializing;
    if (s == "running")      return ComputeJobState::running;
    if (s == "progress")     return ComputeJobState::progress;
    if (s == "completed")    return ComputeJobState::completed;
    if (s == "cancelled")    return ComputeJobState::cancelled;
    return ComputeJobState::failed;
}

HardwareProbeReport LocalComputeService::probeHostHardwareBasic(const juce::File& aiVenvDir)
{
    HardwareProbeReport rep;
    rep.cpuLogicalCores = static_cast<int>(std::thread::hardware_concurrency());
    if (aiVenvDir != juce::File())
    {
        const auto pyExe = aiVenvDir.getChildFile("Scripts").getChildFile("python.exe");
        rep.pythonVenvAvailable = pyExe.existsAsFile();
    }

#if JUCE_WINDOWS
    // Read-only probe via nvidia-smi if present in system path (never modifies drivers or downloads anything)
    const juce::File smiCandidates[] = {
        juce::File("C:\\Windows\\System32\\nvidia-smi.exe"),
        juce::File("C:\\Program Files\\NVIDIA Corporation\\NVSMI\\nvidia-smi.exe")
    };
    juce::File smiExe;
    for (const auto& c : smiCandidates)
    {
        if (c.existsAsFile())
        {
            smiExe = c;
            break;
        }
    }

    if (smiExe.existsAsFile())
    {
        juce::ChildProcess proc;
        juce::StringArray args;
        args.add(smiExe.getFullPathName());
        args.add("--query-gpu=name,driver_version,memory.total,compute_cap");
        args.add("--format=csv,noheader,nounits");
        if (proc.start(args, juce::ChildProcess::wantStdOut))
        {
            const auto out = proc.readAllProcessOutput().trim();
            proc.waitForProcessToFinish(3000);
            const auto lines = juce::StringArray::fromLines(out);
            if (!lines.isEmpty())
            {
                auto cols = juce::StringArray::fromTokens(lines[0], ",", "");
                if (cols.size() >= 4)
                {
                    rep.gpuDetected = true;
                    rep.gpuName = cols[0].trim();
                    rep.driverVersion = cols[1].trim();
                    rep.vramTotalMb = cols[2].trim().getIntValue();
                    rep.computeCapability = cols[3].trim();
                    rep.blackwellSm120Supported = rep.computeCapability.startsWith("12.");
                }
            }
        }
    }
#endif

    juce::String s;
    if (rep.gpuDetected)
    {
        s += "GPU: " + rep.gpuName + " (" + juce::String(rep.vramTotalMb) + " MiB VRAM, driver "
           + rep.driverVersion + ", CC " + rep.computeCapability + ")";
        if (rep.blackwellSm120Supported)
            s += " [Blackwell sm_120 -> requiere PyTorch CUDA cu128+]";
    }
    else
    {
        s += "GPU NVIDIA no detectada (modo CPU disponible).";
    }
    s += "\nCPU: " + juce::String(rep.cpuLogicalCores) + " hilos logicos.";
    s += "\nEntorno aislado IA (venv): " + juce::String(rep.pythonVenvAvailable ? "Detectado" : "No instalado (opt-in)");
    s += "\nPrueba de tensor GPU/CPU: pendiente de instalar/ejecutar runtime IA opt-in.";
    rep.summaryText = s;
    return rep;
}

ComputeJobResult LocalComputeService::runJob(const ComputeJobRequest& request,
                                             const std::atomic<bool>* cancelFlag,
                                             std::function<void(const ComputeJobEvent&)> onEvent)
{
    ComputeJobResult res;
    res.jobId = sanitizeJobId(request.jobId);
    res.modelId = request.modelId;
    const double startMs = juce::Time::getMillisecondCounterHiRes();

    auto emit = [&](ComputeJobState st, double prog, const juce::String& msg, const juce::String& dev = {})
    {
        if (onEvent != nullptr)
        {
            ComputeJobEvent ev;
            ev.protocolVersion = kProtocolVersion;
            ev.jobId = res.jobId;
            ev.state = st;
            ev.progress01 = prog;
            ev.stageMessage = msg;
            ev.elapsedMs = juce::Time::getMillisecondCounterHiRes() - startMs;
            ev.deviceUsed = dev;
            onEvent(ev);
        }
    };

    // Bounded single heavy job concurrency guard
    bool expected = false;
    if (!jobActive.compare_exchange_strong(expected, true, std::memory_order_acq_rel))
    {
        res.finalState = ComputeJobState::failed;
        res.errorMessage = juce::String::fromUTF8("Ya hay una tarea pesada de IA en ejecución (máximo 1 simultánea).");
        return res;
    }

    struct BusyGuard
    {
        std::atomic<bool>& flag;
        ~BusyGuard() { flag.store(false, std::memory_order_release); }
    } busyGuard { jobActive };

    // Priority to real-time audio: reject heavy jobs when recording/looper critical activity is active
    if (request.type != ComputeJobType::probeHardware)
    {
        std::function<bool()> busyCb;
        {
            std::lock_guard<std::mutex> lock(callbackMutex);
            busyCb = audioBusyCallback;
        }
        if (busyCb && busyCb())
        {
            res.finalState = ComputeJobState::failed;
            res.errorMessage = juce::String::fromUTF8("Tarea de IA pospuesta: grabación o proceso de audio en tiempo real activo.");
            emit(ComputeJobState::failed, -1.0, res.errorMessage);
            return res;
        }
    }

    if (!workerExecutable.existsAsFile())
    {
        res.finalState = ComputeJobState::failed;
        res.errorMessage = juce::String::fromUTF8("Ejecutable worker de IA no encontrado: ") + workerExecutable.getFullPathName();
        emit(ComputeJobState::failed, -1.0, res.errorMessage);
        return res;
    }

    // Prepare atomic staging directory if an outputDir was requested
    juce::File stagingDir;
    const bool useStaging = (request.outputDir != juce::File() && request.outputDir.getFullPathName().trim().isNotEmpty());
    if (useStaging)
    {
        const auto health = LocalModelManager::checkStorageHealth(request.outputDir, request.requiredFreeBytes);
        if (!health.driveAvailable || !health.writable || !health.meetsRequiredSpace)
        {
            res.finalState = ComputeJobState::failed;
            res.errorMessage = health.errorMessage.isNotEmpty()
                                   ? health.errorMessage
                                   : juce::String::fromUTF8("Almacenamiento de salida no disponible o sin espacio.");
            emit(ComputeJobState::failed, -1.0, res.errorMessage);
            return res;
        }
        if (!request.outputDir.isDirectory() && !request.outputDir.createDirectory())
        {
            res.finalState = ComputeJobState::failed;
            res.errorMessage = juce::String::fromUTF8("No se pudo crear el directorio de salida.");
            emit(ComputeJobState::failed, -1.0, res.errorMessage);
            return res;
        }
        stagingDir = request.outputDir.getChildFile(".tmp_" + res.jobId);
        if (stagingDir.isDirectory())
            (void) stagingDir.deleteRecursively();
        if (!stagingDir.createDirectory())
        {
            res.finalState = ComputeJobState::failed;
            res.errorMessage = juce::String::fromUTF8("No se pudo crear carpeta temporal de staging.");
            emit(ComputeJobState::failed, -1.0, res.errorMessage);
            return res;
        }
    }

    struct StagingCleanup
    {
        juce::File dir;
        bool committed = false;
        ~StagingCleanup()
        {
            if (!committed && dir != juce::File() && dir.isDirectory())
                (void) dir.deleteRecursively();
        }
    } stagingCleanup { stagingDir, false };

#if JUCE_WINDOWS
    emit(ComputeJobState::initializing, -1.0, "Iniciando proceso auxiliar aislado...");

    // Create anonymous Win32 pipes for stdin & stdout (stderr merged to nul or stdout avoided to keep JSONL pure)
    SECURITY_ATTRIBUTES sa {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hStdinRdRaw = nullptr, hStdinWrRaw = nullptr;
    HANDLE hStdoutRdRaw = nullptr, hStdoutWrRaw = nullptr;
    if (!CreatePipe(&hStdinRdRaw, &hStdinWrRaw, &sa, 0) || !CreatePipe(&hStdoutRdRaw, &hStdoutWrRaw, &sa, 0))
    {
        if (hStdinRdRaw) CloseHandle(hStdinRdRaw);
        if (hStdinWrRaw) CloseHandle(hStdinWrRaw);
        if (hStdoutRdRaw) CloseHandle(hStdoutRdRaw);
        if (hStdoutWrRaw) CloseHandle(hStdoutWrRaw);
        res.finalState = ComputeJobState::failed;
        res.errorMessage = "CreatePipe fallo al iniciar worker IA.";
        return res;
    }

    ScopedWinHandle hStdinRd(hStdinRdRaw), hStdinWr(hStdinWrRaw);
    ScopedWinHandle hStdoutRd(hStdoutRdRaw), hStdoutWr(hStdoutWrRaw);
    SetHandleInformation(hStdinWr.h, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(hStdoutRd.h, HANDLE_FLAG_INHERIT, 0);

    // Windows Job Object guarantees entire child process tree is killed on close/cancel/timeout (zero orphans!)
    ScopedWinHandle hJob(CreateJobObjectW(nullptr, nullptr));
    if (hJob.valid())
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli {};
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(hJob.h, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
    }

    std::wstring cmdLine = quoteWin32Arg(workerExecutable.getFullPathName());
    for (const auto& a : workerPrefixArgs)
    {
        cmdLine.push_back(L' ');
        cmdLine += quoteWin32Arg(a);
    }
    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    STARTUPINFOW si {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = hStdinRd.h;
    si.hStdOutput = hStdoutWr.h;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);

    PROCESS_INFORMATION pi {};
    const BOOL created = CreateProcessW(
        workerExecutable.getFullPathName().toWideCharPointer(),
        cmdBuf.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW | CREATE_SUSPENDED,
        nullptr,
        nullptr,
        &si,
        &pi);

    // Close child ends in parent immediately
    hStdinRd.reset();
    hStdoutWr.reset();

    if (!created)
    {
        res.finalState = ComputeJobState::failed;
        res.errorMessage = "CreateProcessW fallo (codigo " + juce::String(static_cast<int>(GetLastError())) + ").";
        emit(ComputeJobState::failed, -1.0, res.errorMessage);
        return res;
    }

    ScopedWinHandle hProcess(pi.hProcess), hThread(pi.hThread);
    if (hJob.valid())
        AssignProcessToJobObject(hJob.h, hProcess.h);
    ResumeThread(hThread.h);

    // Build JSONL v1 job request payload
    auto reqObj = std::make_unique<juce::DynamicObject>();
    reqObj->setProperty("protocolVersion", kProtocolVersion);
    reqObj->setProperty("cmd", "run");
    reqObj->setProperty("jobId", res.jobId);
    reqObj->setProperty("type", jobTypeToString(request.type));
    reqObj->setProperty("inputPath", request.inputFile.getFullPathName());
    reqObj->setProperty("outputDir", useStaging ? stagingDir.getFullPathName() : juce::String());
    reqObj->setProperty("modelId", request.modelId);
    reqObj->setProperty("devicePreference", devicePrefToString(request.devicePreference));
    reqObj->setProperty("maxCpuThreads", std::clamp(request.maxCpuThreads, 1, 16));
    if (!request.options.isVoid())
        reqObj->setProperty("options", request.options);

    const std::string lineToSend = juce::JSON::toString(juce::var(reqObj.release()), true).toStdString() + "\n";
    if (!writeAllToPipe(hStdinWr.h, lineToSend))
    {
        if (hJob.valid()) TerminateJobObject(hJob.h, 1);
        res.finalState = ComputeJobState::failed;
        res.errorMessage = "Error enviando solicitud JSONL al worker IA.";
        return res;
    }

    // Read JSONL responses with non-blocking PeekNamedPipe loop to enforce cancellation & timeout cleanly
    std::string readBuffer;
    bool cancelSent = false;
    double cancelSentMs = 0.0;
    bool gotTerminalResult = false;
    juce::StringArray stagedArtifacts;
    const int effectiveTimeoutMs = std::max(500, request.timeoutMs);

    while (true)
    {
        const double elapsed = juce::Time::getMillisecondCounterHiRes() - startMs;

        // Check cancellation
        if (cancelFlag != nullptr && cancelFlag->load(std::memory_order_acquire))
        {
            if (!cancelSent)
            {
                cancelSent = true;
                cancelSentMs = elapsed;
                auto cObj = std::make_unique<juce::DynamicObject>();
                cObj->setProperty("protocolVersion", kProtocolVersion);
                cObj->setProperty("cmd", "cancel");
                cObj->setProperty("jobId", res.jobId);
                const std::string cLine = juce::JSON::toString(juce::var(cObj.release()), true).toStdString() + "\n";
                (void) writeAllToPipe(hStdinWr.h, cLine);
                emit(ComputeJobState::cancelled, -1.0, "Cancelando tarea de IA...");
            }
            else if (elapsed - cancelSentMs > 400.0)
            {
                if (hJob.valid()) TerminateJobObject(hJob.h, 2);
                else TerminateProcess(hProcess.h, 2);
                res.finalState = ComputeJobState::cancelled;
                res.errorMessage = "Tarea cancelada por el usuario.";
                break;
            }
        }

        // Check timeout
        if (elapsed > static_cast<double>(effectiveTimeoutMs))
        {
            if (hJob.valid()) TerminateJobObject(hJob.h, 3);
            else TerminateProcess(hProcess.h, 3);
            res.finalState = ComputeJobState::failed;
            res.errorMessage = "Timeout del worker IA tras " + juce::String(effectiveTimeoutMs) + " ms.";
            emit(ComputeJobState::failed, -1.0, res.errorMessage);
            break;
        }

        DWORD avail = 0;
        const BOOL peekOk = PeekNamedPipe(hStdoutRd.h, nullptr, 0, nullptr, &avail, nullptr);
        if (peekOk && avail > 0)
        {
            char chunk[4096];
            DWORD readNow = 0;
            const DWORD toRead = std::min<DWORD>(avail, sizeof(chunk));
            if (ReadFile(hStdoutRd.h, chunk, toRead, &readNow, nullptr) && readNow > 0)
            {
                readBuffer.append(chunk, readNow);
                if (readBuffer.size() > kMaxJsonLineBytes * 2)
                {
                    if (hJob.valid()) TerminateJobObject(hJob.h, 4);
                    res.finalState = ComputeJobState::failed;
                    res.errorMessage = "Limite de framing JSONL excedido (>1 MB).";
                    break;
                }

                size_t nlPos = std::string::npos;
                while ((nlPos = readBuffer.find('\n')) != std::string::npos)
                {
                    std::string line = readBuffer.substr(0, nlPos);
                    readBuffer.erase(0, nlPos + 1);
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();
                    if (line.empty())
                        continue;

                    juce::var parsed;
                    if (juce::JSON::parse(juce::String::fromUTF8(line.c_str(), static_cast<int>(line.size())), parsed).failed()
                        || !parsed.isObject())
                        continue;

                    auto* o = parsed.getDynamicObject();
                    if (o == nullptr || static_cast<int>(o->getProperty("protocolVersion")) != kProtocolVersion)
                        continue;

                    const auto evType = o->getProperty("event").toString();
                    if (evType == "progress" || evType == "status")
                    {
                        const auto st = stateFromString(o->getProperty("state").toString());
                        const double prog = o->hasProperty("progress") ? static_cast<double>(o->getProperty("progress")) : -1.0;
                        emit(st, prog, o->getProperty("message").toString(), o->getProperty("device").toString());
                    }
                    else if (evType == "result")
                    {
                        gotTerminalResult = true;
                        res.ok = static_cast<bool>(o->getProperty("ok"));
                        res.finalState = stateFromString(o->getProperty("state").toString());
                        res.modelRevision = o->getProperty("modelRevision").toString();
                        res.deviceUsed = o->getProperty("device").toString();
                        res.peakRamMb = static_cast<double>(o->getProperty("peakRamMb"));
                        res.peakVramMb = static_cast<double>(o->getProperty("peakVramMb"));
                        res.errorMessage = o->getProperty("error").toString();
                        res.metrics = o->getProperty("metrics");
                        if (auto* warns = o->getProperty("warnings").getArray())
                            for (const auto& w : *warns) res.warnings.add(w.toString());
                        if (auto* arts = o->getProperty("artifacts").getArray())
                            for (const auto& a : *arts) stagedArtifacts.add(a.toString());
                    }
                }
            }
        }
        else
        {
            const DWORD waitRes = WaitForSingleObject(hProcess.h, 25);
            if (waitRes == WAIT_OBJECT_0)
            {
                // Drain any remaining bytes on pipe after process exit
                DWORD tailAvail = 0;
                if (PeekNamedPipe(hStdoutRd.h, nullptr, 0, nullptr, &tailAvail, nullptr) && tailAvail > 0)
                    continue;
                break;
            }
        }
    }

    hStdinWr.reset();
    WaitForSingleObject(hProcess.h, 500);
    if (hJob.valid())
        TerminateJobObject(hJob.h, 0);

    res.elapsedMs = juce::Time::getMillisecondCounterHiRes() - startMs;

    if (!gotTerminalResult && res.finalState != ComputeJobState::cancelled && res.errorMessage.isEmpty())
    {
        res.ok = false;
        res.finalState = ComputeJobState::failed;
        res.errorMessage = juce::String::fromUTF8("El worker IA terminó inesperadamente sin devolver resultado.");
    }

    // Atomic commit from stagingDir -> request.outputDir ONLY when job completed cleanly
    if (res.ok && res.finalState == ComputeJobState::completed && useStaging)
    {
        bool allMoved = true;
        juce::StringArray finalPaths;
        for (const auto& art : stagedArtifacts)
        {
            const juce::File src = juce::File::isAbsolutePath(art) ? juce::File(art) : stagingDir.getChildFile(art);
            if (!src.existsAsFile() || src.getSize() <= 0)
            {
                allMoved = false;
                res.errorMessage = juce::String::fromUTF8("Artefacto de salida faltante o vacío: ") + art;
                break;
            }
            const juce::File dst = request.outputDir.getChildFile(src.getFileName());
            if (!src.moveFileTo(dst))
            {
                allMoved = false;
                res.errorMessage = juce::String::fromUTF8("Error moviendo artefacto atómicamente: ") + src.getFileName();
                break;
            }
            finalPaths.add(dst.getFullPathName());
        }

        if (allMoved)
        {
            res.artifacts = std::move(finalPaths);
            stagingCleanup.committed = true;
            (void) stagingDir.deleteRecursively();
        }
        else
        {
            res.ok = false;
            res.finalState = ComputeJobState::failed;
        }
    }
    else if (res.ok)
    {
        res.artifacts = stagedArtifacts;
    }

    emit(res.finalState, res.ok ? 1.0 : -1.0, res.ok ? "Completado" : res.errorMessage, res.deviceUsed);
    return res;
#else
    res.finalState = ComputeJobState::failed;
    res.errorMessage = "LocalComputeService solo esta soportado en Windows x64.";
    return res;
#endif
}

} // namespace omnitube::ai
