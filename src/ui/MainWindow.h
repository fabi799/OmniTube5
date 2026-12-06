#pragma once

#include "ui/MainComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace omnitube::ui
{
class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow(const juce::String& name,
               AudioEngine& engine,
               RecoveryJournal& journal,
               const StartupDecision& startup,
               const AmpliTubeInstallationInfo& ampliTubeInfo);

    void closeButtonPressed() override;
};
} // namespace omnitube::ui
