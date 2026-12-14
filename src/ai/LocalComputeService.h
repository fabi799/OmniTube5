#pragma once

#include "ai/LocalModelManager.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>

namespace omnitube::ai
{

enum class ComputeDevicePreference
{
    autoBest = 0,
    gpuOnly = 1,
    cpuOnly = 2
};

enum class ComputeJobType
{
    probeHardware = 0,
    stemSeparation = 1,
    audioAlignment = 2,
    pitchEval = 3,
    audioToTab = 4
};

enum class ComputeJobState
{
    queued = 0,
    initializing,
    running,
    progress,
    completed,
    cancelled,
    failed
};

struct ComputeJobRequest
{
    juce::String jobId;
    ComputeJobType type = ComputeJobType::probeHardware;
    juce::File inputFile;
    juce::File outputDir;
    juce::String modelId;
    ComputeDevicePreference devicePreference = ComputeDevicePreference::autoBest;
    int maxCpuThreads = 4;
    int timeoutMs = 120000;
    int64_t requiredFreeBytes = 0;
    juce::var options;
};

struct ComputeJobEvent
{
    int protocolVersion = 1;
    juce::String jobId;
    ComputeJobState state = ComputeJobState::queued;
    double progress01 = -1.0; // < 0 means honest indeterminate progress (never invented)
    juce::String stageMessage;
    double elapsedMs = 0.0;
    juce::String deviceUsed;
    juce::StringArray warnings;
};

struct ComputeJobResult
{
    bool ok = false;
    ComputeJobState finalState = ComputeJobState::failed;
    juce::String jobId;
    juce::String modelId;
    juce::String modelRevision;
    juce::String deviceUsed;
    double elapsedMs = 0.0;
    double peakRamMb = 0.0;
    double peakVramMb = 0.0;
    juce::StringArray artifacts; // Validated final artifact paths after atomic move
    juce::StringArray warnings;
    juce::var metrics;
    juce::String errorMessage;
};

struct HardwareProbeReport
{
    bool gpuDetected = false;
    juce::String gpuName;
    juce::String driverVersion;
    juce::String cudaRuntimeVersion;
    juce::String computeCapability;
    bool blackwellSm120Supported = false;
    int vramTotalMb = 0;
    int cpuLogicalCores = 0;
    bool pythonVenvAvailable = false;
    juce::String pytorchVersion;
    bool onnxRuntimeAvailable = false;
    bool tensorTestPassed = false;
    juce::String summaryText;
    juce::String errorMessage;
};

// Shared local-first out-of-process compute service (00_LOCAL_FIRST.md).
// - Communicates strictly over Win32 anonymous stdin/stdout pipes with JSONL framing (no network port, no shell).
// - Attaches every spawned worker to a Windows Job Object (KILL_ON_JOB_CLOSE) -> zero orphan processes.
// - Enforces single concurrent heavy job, atomic staging (.tmp_<jobId>), and audio-RT priority checks.
class LocalComputeService
{
public:
    static constexpr int kProtocolVersion = 1;
    static constexpr size_t kMaxJsonLineBytes = 1024 * 1024; // 1 MB framing ceiling

    LocalComputeService() = default;
    ~LocalComputeService();

    // Configures the worker executable and optional fixed prefix arguments (e.g. python.exe + ai_worker.py).
    void setWorkerCommand(const juce::File& executable, const juce::StringArray& prefixArgs = {});
    [[nodiscard]] const juce::File& getWorkerExecutable() const noexcept { return workerExecutable; }

    // Audio-priority hook: if this returns true, heavy compute jobs are cleanly deferred/rejected
    // so real-time guitar recording/processing is never disturbed.
    void setAudioBusyCallback(std::function<bool()> callback);

    // Executes a single isolated job synchronously on the calling (non-RT, non-UI) thread.
    // Bounded to 1 concurrent heavy job via internal atomic guard.
    [[nodiscard]] ComputeJobResult runJob(const ComputeJobRequest& request,
                                          const std::atomic<bool>* cancelFlag = nullptr,
                                          std::function<void(const ComputeJobEvent&)> onEvent = nullptr);

    [[nodiscard]] bool isBusy() const noexcept { return jobActive.load(std::memory_order_acquire); }

    // Lightweight read-only host hardware probe (CPU cores + nvidia-smi if present; never downloads anything).
    [[nodiscard]] static HardwareProbeReport probeHostHardwareBasic(const juce::File& aiVenvDir = {});

    [[nodiscard]] static juce::String jobTypeToString(ComputeJobType type);
    [[nodiscard]] static juce::String devicePrefToString(ComputeDevicePreference pref);
    [[nodiscard]] static juce::String stateToString(ComputeJobState state);
    [[nodiscard]] static ComputeJobState stateFromString(const juce::String& str);

private:
    juce::File workerExecutable;
    juce::StringArray workerPrefixArgs;
    std::mutex callbackMutex;
    std::function<bool()> audioBusyCallback;
    std::atomic<bool> jobActive { false };
};

} // namespace omnitube::ai
