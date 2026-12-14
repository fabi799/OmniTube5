#include <juce_core/juce_core.h>

#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>

namespace
{
void emitJson(const juce::var& v)
{
    std::cout << juce::JSON::toString(v, true) << "\n" << std::flush;
}

juce::var makeProgress(const juce::String& jobId, double progress, const juce::String& msg)
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty("protocolVersion", 1);
    o->setProperty("event", "progress");
    o->setProperty("jobId", jobId);
    o->setProperty("state", "progress");
    o->setProperty("progress", progress);
    o->setProperty("message", msg);
    o->setProperty("device", "cpu-test");
    return juce::var(o.release());
}

juce::var makeResult(const juce::String& jobId,
                     bool ok,
                     const juce::String& state,
                     const juce::StringArray& artifacts,
                     const juce::String& error)
{
    auto o = std::make_unique<juce::DynamicObject>();
    o->setProperty("protocolVersion", 1);
    o->setProperty("event", "result");
    o->setProperty("jobId", jobId);
    o->setProperty("ok", ok);
    o->setProperty("state", state);
    o->setProperty("modelRevision", "test-rev-1");
    o->setProperty("device", "cpu-test");
    o->setProperty("peakRamMb", 12.5);
    o->setProperty("peakVramMb", 0.0);
    juce::Array<juce::var> arr;
    for (const auto& a : artifacts) arr.add(a);
    o->setProperty("artifacts", arr);
    o->setProperty("error", error);
    return juce::var(o.release());
}
} // namespace

int main()
{
    std::string line;
    if (!std::getline(std::cin, line))
        return 1;

    juce::var parsed;
    if (juce::JSON::parse(juce::String::fromUTF8(line.c_str(), static_cast<int>(line.size())), parsed).failed()
        || !parsed.isObject())
        return 1;

    auto* req = parsed.getDynamicObject();
    const auto jobId = req->getProperty("jobId").toString();
    const auto outDir = juce::File(req->getProperty("outputDir").toString());
    juce::String mode = "complete";
    if (auto* opts = req->getProperty("options").getDynamicObject())
        mode = opts->getProperty("testMode").toString();

    if (mode == "complete")
    {
        emitJson(makeProgress(jobId, 0.25, "Preparando fixture"));
        emitJson(makeProgress(jobId, 0.75, "Generando salida"));
        juce::StringArray arts;
        if (outDir.isDirectory())
        {
            const auto f = outDir.getChildFile("stem_guitar.wav");
            (void) f.replaceWithText("RIFF_SYNTH_TEST_ARTIFACT");
            arts.add(f.getFileName());
        }
        emitJson(makeResult(jobId, true, "completed", arts, {}));
        return 0;
    }

    if (mode == "slow_cancel")
    {
        emitJson(makeProgress(jobId, 0.1, "Esperando cancelacion..."));
        // Listen for cancel command on stdin while looping
        std::atomic<bool> cancelled { false };
        std::thread reader([&]
        {
            std::string cancelLine;
            while (std::getline(std::cin, cancelLine))
            {
                if (cancelLine.find("\"cancel\"") != std::string::npos)
                {
                    cancelled.store(true, std::memory_order_release);
                    break;
                }
            }
        });
        for (int i = 0; i < 100 && !cancelled.load(std::memory_order_acquire); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (reader.joinable())
            reader.detach();
        emitJson(makeResult(jobId, false, "cancelled", {}, "Cancelled cooperatively"));
        return 0;
    }

    if (mode == "timeout_hang")
    {
        emitJson(makeProgress(jobId, -1.0, "Simulando bloqueo..."));
        std::this_thread::sleep_for(std::chrono::seconds(15));
        return 0;
    }

    if (mode == "partial_crash")
    {
        if (outDir.isDirectory())
            (void) outDir.getChildFile("partial_uncommitted.wav").replaceWithText("PARTIAL");
        return 42; // Abrupt exit without emitting result
    }

    emitJson(makeResult(jobId, false, "failed", {}, "Simulated worker error: " + mode));
    return 1;
}
