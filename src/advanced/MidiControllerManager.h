#pragma once

#include "core/AppPaths.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace omnitube::advanced
{
enum class MidiAction
{
    toggleMute = 0,
    toggleBypass = 1,
    toggleMetronome = 2,
    toggleTunerMute = 3,
    looperRecPlay = 4,
    looperStop = 5,
    looperUndo = 6,
    loadSceneSlot = 7
};

struct MidiBinding
{
    int channel = 0; // 0 = any channel, 1..16 = specific
    bool isProgramChange = false;
    int number = 0; // CC number or Program number
    MidiAction action = MidiAction::toggleBypass;
    int sceneSlot = 0;
};

struct ShortMidiEvent
{
    std::uint8_t b0 = 0;
    std::uint8_t b1 = 0;
    std::uint8_t b2 = 0;
    std::uint8_t size = 0;
};

// Real MIDI input manager, MIDI Learn, and lock-free VST3 MIDI forwarding (PROJECT_SPEC.md §8, §20).
class MidiControllerManager final : private juce::MidiInputCallback
{
public:
    explicit MidiControllerManager(const AppPaths& paths = AppPaths {});
    ~MidiControllerManager() override;

    [[nodiscard]] static juce::Array<juce::MidiDeviceInfo> getAvailableMidiInputDevices();
    [[nodiscard]] bool openMidiInputByIdentifier(const juce::String& identifier);
    void closeMidiInput();
    [[nodiscard]] juce::String getActiveDeviceName() const;

    void armMidiLearn(MidiAction action, int sceneSlot = 0);
    void cancelMidiLearn();
    [[nodiscard]] bool isMidiLearnArmed() const noexcept { return learnArmed.load(std::memory_order_acquire); }

    // Deterministic entry point (invoked by JUCE MidiInputCallback AND directly by unit tests)
    void processIncomingMidiMessage(const juce::MidiMessage& message);

    // Wait-free RT audio thread drain into preallocated pluginMidiBuffer (ZERO allocations!)
    void drainMidiToRtBuffer(juce::MidiBuffer& destBuffer) noexcept;

    [[nodiscard]] std::vector<MidiBinding> listBindings() const;
    void clearBindings();
    [[nodiscard]] juce::String getLastMidiActivitySummary() const;
    [[nodiscard]] juce::File getBindingsFile() const;

    static juce::String actionToDisplayName(MidiAction action, int sceneSlot = 0);

    std::function<void(MidiAction, int)> onActionTriggered;
    bool dispatchSynchronouslyForTest = false;

private:
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& message) override;
    void loadBindingsFromDisk();
    void saveBindingsToDisk() const;

    AppPaths appPaths;
    std::unique_ptr<juce::MidiInput> activeMidiInput;
    juce::String activeDeviceName;

    mutable std::mutex bindingsMutex;
    std::vector<MidiBinding> bindings;
    juce::String lastActivitySummary { "Sin actividad MIDI" };

    std::atomic<bool> learnArmed { false };
    std::atomic<int> learnAction { static_cast<int>(MidiAction::toggleBypass) };
    std::atomic<int> learnSceneSlot { 0 };

    // Lock-free SPSC MIDI FIFO (MIDI callback thread -> RT audio thread)
    static constexpr int kMidiFifoCapacity = 256;
    juce::AbstractFifo rtMidiFifo { kMidiFifoCapacity };
    std::array<ShortMidiEvent, kMidiFifoCapacity> rtMidiRing {};
};
} // namespace omnitube::advanced
