#pragma once

#include "amplitube/AmpliTubeLocator.h"
#include "core/AppPaths.h"
#include "scenes/SceneManager.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace omnitube::ui
{
// "Mis sonidos" section (PROJECT_SPEC.md §9.3, §9.4, §9.6).
// Top pane: OmniTube 5 scenes (full CRUD, favorites, export/import).
// Bottom pane: Original AmpliTube 5 presets (STRICTLY READ-ONLY + optional local backup).
class MySoundsComponent final : public juce::Component
{
public:
    MySoundsComponent(const AppPaths& paths,
                      SceneManager& sceneMgr,
                      const juce::File& initialPresetsDir);
    ~MySoundsComponent() override = default;

    void ensureLoaded();
    [[nodiscard]] bool isLoaded() const noexcept { return initialDataLoaded; }
    void refreshScenes();
    void refreshPresets(const juce::File& presetsDir);

    void paint(juce::Graphics& g) override;
    void resized() override;

    std::function<void(const juce::String& sceneId)> onLoadSceneRequested;
    std::function<void(const juce::File& newPresetsDir)> onPresetsFolderChanged;
    std::function<void(const juce::String& presetName)> onSelectPresetHint;

private:
    class ScenesListModel final : public juce::ListBoxModel
    {
    public:
        explicit ScenesListModel(MySoundsComponent& ownerRef) : owner(ownerRef) {}
        int getNumRows() override;
        void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
        void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
        void selectedRowsChanged(int lastRowSelected) override;

    private:
        MySoundsComponent& owner;
    };

    class PresetsListModel final : public juce::ListBoxModel
    {
    public:
        explicit PresetsListModel(MySoundsComponent& ownerRef) : owner(ownerRef) {}
        int getNumRows() override;
        void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
        void selectedRowsChanged(int lastRowSelected) override;

    private:
        MySoundsComponent& owner;
    };

    void applySceneFilter();
    void applyPresetFilter();
    void updateActionButtons();

    void handleLoadSelectedScene();
    void handleToggleFavorite();
    void handleDuplicateScene();
    void handleExportScene();
    void handleImportScene();
    void handleDeleteScene();
    void handleChoosePresetsFolder();
    void handleBackupPresets();

    AppPaths appPaths;
    SceneManager& sceneManager;
    juce::File currentPresetsDir;
    bool initialDataLoaded = false;

    std::vector<SceneRecord> allScenes;
    std::vector<SceneRecord> filteredScenes;

    std::vector<PresetFileEntry> allPresets;
    std::vector<PresetFileEntry> filteredPresets;

    ScenesListModel scenesModel { *this };
    PresetsListModel presetsModel { *this };
    std::unique_ptr<juce::FileChooser> activeFileChooser;

    // Scenes section UI
    juce::Label scenesHeaderLabel;
    juce::TextEditor sceneSearchBox;
    juce::ComboBox categoryFilterBox;
    juce::ToggleButton favoritesOnlyToggle;
    juce::ListBox scenesListBox;
    juce::TextButton loadSceneButton;
    juce::TextButton favoriteButton;
    juce::TextButton duplicateButton;
    juce::TextButton exportButton;
    juce::TextButton importButton;
    juce::TextButton deleteButton;
    juce::Label statusLabel;

    // Read-only AmpliTube presets section UI
    juce::Label presetsHeaderLabel;
    juce::Label presetsInfoBanner;
    juce::TextEditor presetSearchBox;
    juce::TextButton refreshPresetsButton;
    juce::TextButton choosePresetsFolderButton;
    juce::TextButton openPresetsExplorerButton;
    juce::TextButton backupPresetsButton;
    juce::ListBox presetsListBox;
};
} // namespace omnitube::ui
