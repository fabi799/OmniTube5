#include "advanced/MidiControllerManager.h"
#include "core/RecoveryJournal.h"

#include <juce_events/juce_events.h>

#include <algorithm>

namespace omnitube::advanced
{
MidiControllerManager::MidiControllerManager(const AppPaths& paths)
    : appPaths(paths)
{
    loadBindingsFromDisk();
}

MidiControllerManager::~MidiControllerManager()
{
    closeMidiInput();
}

juce::File MidiControllerManager::getBindingsFile() const
{
    return appPaths.getPracticeDir().getChildFile("midi_bindings.json");
}

juce::Array<juce::MidiDeviceInfo> MidiControllerManager::getAvailableMidiInputDevices()
{
    return juce::MidiInput::getAvailableDevices();
}

bool MidiControllerManager::openMidiInputByIdentifier(const juce::String& identifier)
{
    closeMidiInput();
    if (identifier.isEmpty())
        return false;

    activeMidiInput = juce::MidiInput::openDevice(identifier, this);
    if (activeMidiInput == nullptr)
        return false;

    activeDeviceName = activeMidiInput->getName();
    activeMidiInput->start();
    return true;
}

void MidiControllerManager::closeMidiInput()
{
    if (activeMidiInput != nullptr)
    {
        activeMidiInput->stop();
        activeMidiInput.reset();
    }
    activeDeviceName.clear();
}

juce::String MidiControllerManager::getActiveDeviceName() const
{
    return activeDeviceName;
}

void MidiControllerManager::armMidiLearn(MidiAction action, int sceneSlot)
{
    learnAction.store(static_cast<int>(action), std::memory_order_relaxed);
    learnSceneSlot.store(sceneSlot, std::memory_order_relaxed);
    learnArmed.store(true, std::memory_order_release);
}

void MidiControllerManager::cancelMidiLearn()
{
    learnArmed.store(false, std::memory_order_release);
}

void MidiControllerManager::handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message)
{
    processIncomingMidiMessage(message);
}

void MidiControllerManager::processIncomingMidiMessage(const juce::MidiMessage& message)
{
    // 1. Forward short MIDI messages lock-free to AudioEngine -> VST3 plugin
    const int rawSize = message.getRawDataSize();
    if (rawSize >= 1 && rawSize <= 3)
    {
        const auto* raw = message.getRawData();
        ShortMidiEvent ev;
        ev.size = static_cast<std::uint8_t>(rawSize);
        ev.b0 = raw[0];
        ev.b1 = (rawSize >= 2) ? raw[1] : 0;
        ev.b2 = (rawSize >= 3) ? raw[2] : 0;

        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        rtMidiFifo.prepareToWrite(1, start1, size1, start2, size2);
        if (size1 == 1)
        {
            rtMidiRing[static_cast<size_t>(start1)] = ev;
            rtMidiFifo.finishedWrite(1);
        }
    }

    const bool isCc = message.isController();
    const bool isPc = message.isProgramChange();
    if (!isCc && !isPc)
        return;

    // For CC triggers, fire on button press / high value (>= 64)
    if (isCc && message.getControllerValue() < 64)
        return;

    const int ch = message.getChannel();
    const int num = isPc ? message.getProgramChangeNumber() : message.getControllerNumber();

    {
        std::lock_guard<std::mutex> lock(bindingsMutex);
        lastActivitySummary = (isPc ? ("PC #" + juce::String(num)) : ("CC #" + juce::String(num) + " val=" + juce::String(message.getControllerValue())))
                            + " (Ch " + juce::String(ch) + ")";
    }

    // 2. MIDI Learn capture
    if (learnArmed.exchange(false, std::memory_order_acq_rel))
    {
        MidiBinding nb;
        nb.channel = ch;
        nb.isProgramChange = isPc;
        nb.number = num;
        nb.action = static_cast<MidiAction>(learnAction.load(std::memory_order_relaxed));
        nb.sceneSlot = learnSceneSlot.load(std::memory_order_relaxed);

        {
            std::lock_guard<std::mutex> lock(bindingsMutex);
            bindings.erase(std::remove_if(bindings.begin(), bindings.end(),
                                          [&](const MidiBinding& b)
                                          {
                                              return b.isProgramChange == nb.isProgramChange
                                                  && b.number == nb.number
                                                  && b.channel == nb.channel;
                                          }),
                           bindings.end());
            bindings.push_back(nb);
        }
        saveBindingsToDisk();
        return;
    }

    // 3. Match existing bindings and dispatch action
    std::vector<std::pair<MidiAction, int>> matched;
    {
        std::lock_guard<std::mutex> lock(bindingsMutex);
        for (const auto& b : bindings)
        {
            const bool chMatch = (b.channel == 0 || b.channel == ch);
            if (chMatch && b.isProgramChange == isPc && b.number == num)
                matched.emplace_back(b.action, b.sceneSlot);
        }
    }

    if (!matched.empty() && onActionTriggered)
    {
        for (const auto& m : matched)
        {
            if (dispatchSynchronouslyForTest)
            {
                onActionTriggered(m.first, m.second);
            }
            else
            {
                auto cb = onActionTriggered;
                const auto act = m.first;
                const int slot = m.second;
                juce::MessageManager::callAsync([cb, act, slot] { cb(act, slot); });
            }
        }
    }
}

void MidiControllerManager::drainMidiToRtBuffer(juce::MidiBuffer& destBuffer) noexcept
{
    const int avail = rtMidiFifo.getNumReady();
    if (avail <= 0)
        return;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    rtMidiFifo.prepareToRead(avail, start1, size1, start2, size2);

    auto pushRange = [&](int start, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const auto& ev = rtMidiRing[static_cast<size_t>(start + i)];
            if (ev.size >= 1 && ev.size <= 3)
            {
                const std::uint8_t bytes[3] = { ev.b0, ev.b1, ev.b2 };
                destBuffer.addEvent(bytes, static_cast<int>(ev.size), 0);
            }
        }
    };

    if (size1 > 0) pushRange(start1, size1);
    if (size2 > 0) pushRange(start2, size2);
    rtMidiFifo.finishedRead(size1 + size2);
}

std::vector<MidiBinding> MidiControllerManager::listBindings() const
{
    std::lock_guard<std::mutex> lock(bindingsMutex);
    return bindings;
}

void MidiControllerManager::clearBindings()
{
    {
        std::lock_guard<std::mutex> lock(bindingsMutex);
        bindings.clear();
    }
    saveBindingsToDisk();
}

juce::String MidiControllerManager::getLastMidiActivitySummary() const
{
    std::lock_guard<std::mutex> lock(bindingsMutex);
    return lastActivitySummary;
}

juce::String MidiControllerManager::actionToDisplayName(MidiAction action, int sceneSlot)
{
    switch (action)
    {
        case MidiAction::toggleMute:      return "Mute de emergencia";
        case MidiAction::toggleBypass:    return "Bypass AmpliTube VST3";
        case MidiAction::toggleMetronome: return juce::String::fromUTF8("Metrónomo Start/Stop");
        case MidiAction::toggleTunerMute: return juce::String::fromUTF8("Mute afinación");
        case MidiAction::looperRecPlay:   return "Looper Rec/Play/Overdub";
        case MidiAction::looperStop:      return "Looper Stop";
        case MidiAction::looperUndo:      return "Looper Undo";
        case MidiAction::loadSceneSlot:   return "Cargar escena #" + juce::String(sceneSlot + 1);
    }
    return "Accion MIDI";
}

void MidiControllerManager::loadBindingsFromDisk()
{
    const auto file = getBindingsFile();
    if (!file.existsAsFile())
        return;

    juce::var parsed;
    if (juce::JSON::parse(file.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return;

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return;

    const auto arrVar = root->getProperty("bindings");
    if (!arrVar.isArray())
        return;

    std::lock_guard<std::mutex> lock(bindingsMutex);
    bindings.clear();
    for (const auto& item : *arrVar.getArray())
    {
        if (auto* obj = item.getDynamicObject())
        {
            MidiBinding b;
            b.channel = static_cast<int>(obj->getProperty("channel"));
            b.isProgramChange = static_cast<bool>(obj->getProperty("isProgramChange"));
            b.number = static_cast<int>(obj->getProperty("number"));
            b.action = static_cast<MidiAction>(std::clamp(static_cast<int>(obj->getProperty("action")), 0, 7));
            b.sceneSlot = static_cast<int>(obj->getProperty("sceneSlot"));
            bindings.push_back(b);
        }
    }
}

void MidiControllerManager::saveBindingsToDisk() const
{
    if (!appPaths.ensureUserDirectoriesExist())
        return;

    std::vector<MidiBinding> copy;
    {
        std::lock_guard<std::mutex> lock(bindingsMutex);
        copy = bindings;
    }

    juce::Array<juce::var> arr;
    for (const auto& b : copy)
    {
        auto obj = std::make_unique<juce::DynamicObject>();
        obj->setProperty("channel", b.channel);
        obj->setProperty("isProgramChange", b.isProgramChange);
        obj->setProperty("number", b.number);
        obj->setProperty("action", static_cast<int>(b.action));
        obj->setProperty("sceneSlot", b.sceneSlot);
        arr.add(juce::var(obj.release()));
    }

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", 1);
    root->setProperty("bindings", arr);
    (void) RecoveryJournal::writeAtomicTextFile(getBindingsFile(), juce::JSON::toString(juce::var(root.release()), false));
}
} // namespace omnitube::advanced
