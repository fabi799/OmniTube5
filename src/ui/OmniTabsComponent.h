#pragma once

#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "omnitabs/LocalAudioAligner.h"
#include "omnitabs/SongLibrary.h"
#include "omnitabs/SyncMap.h"
#include "omnitabs/TabSearchProviders.h"
#include "omnitabs/TransportCoordinator.h"
#include "scenes/SceneManager.h"
#include "ui/DesignSystem.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <atomic>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace omnitube::ui
{

class OmniTabsComponent final : public juce::Component,
                                public juce::FileDragAndDropTarget,
                                private juce::ListBoxModel,
                                private juce::Timer
{
public:
    OmniTabsComponent(const AppPaths& paths,
                      AudioEngine& engine,
                      SceneManager& scenes);
    ~OmniTabsComponent() override;

    // Called by MainComponent when the OmniTabs tab becomes active/inactive.
    // WebView2 is created lazily on first activation (zero startup overhead).
    void onModuleActivated(bool headlessCaptureMode = false);
    void onModuleDeactivated();
    void refreshSceneAssociations();

    void paint(juce::Graphics& g) override;
    void resized() override;

    // Drag & drop for Guitar Pro / MusicXML files
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    std::function<void(const juce::String& sceneId)> onLoadSceneRequested;

private:
    // ListBoxModel for song library
    int getNumRows() override;
    void paintListBoxItem(int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;

    void timerCallback() override;

    void ensureWebViewCreated();
    [[nodiscard]] juce::File locateOmniTabsAssetsDir() const;
    [[nodiscard]] std::optional<juce::WebBrowserComponent::Resource> handleWebResourceRequest(const juce::String& urlPath);
    void handleWebEvent(const juce::var& payload);
    void evalJs(const juce::String& script);

    void refreshLibraryView();
    void loadSongEntry(const omnitabs::SongLibraryEntry& entry);
    void loadDemoFixture();
    void importScoreViaChooser();
    void importScoreFile(const juce::File& file);
    void selectLocalAudioViaChooser();
    void applyYouTubeUrlOrId();
    void runAssistedLocalAlignment();
    void cancelAlignmentIfRunning();

    void setClockMode(omnitabs::SyncClockMode mode);
    void togglePlayPause();
    void stopPlayback();
    void applyLoopToEngine();
    void applySpeedToEngine(double speed);
    void pushSyncMapToWeb();
    void addSyncPointAtCurrentPosition();
    void refreshSyncPointsLabel();
    void updateStatus(const juce::String& msg);

    AppPaths appPaths;
    AudioEngine& audioEngine;
    SceneManager& sceneManager;

    omnitabs::SongLibrary library;
    omnitabs::SyncMap activeSyncMap;
    omnitabs::TransportCoordinator transport;

    std::vector<omnitabs::SongLibraryEntry> filteredEntries;
    std::optional<omnitabs::SongLibraryEntry> currentSong;
    std::vector<SceneRecord> cachedScenes;

    bool moduleActive = false;
    bool webViewInitialized = false;
    bool webPageReady = false;
    bool isDarkScoreTheme = true;
    bool isHorizontalLayout = false;
    bool showRightPanel = true;
    double currentZoom = 1.0;
    double lastWebMediaTimeMs = 0.0;
    int lastClickedBarIndex = 0;
    double lastClickedBarPosition = 0.0;
    std::mutex activeScoreMutex;
    std::vector<std::byte> activeScoreBytes;
    uint64_t activeScoreNonce = 0;
    bool pendingScoreLoad = false;
    juce::String statusMessage;

    std::unique_ptr<juce::WebBrowserComponent> webView;
    std::unique_ptr<juce::FileChooser> activeChooser;

    // Background local audio DTW aligner thread
    std::atomic<bool> alignCancelFlag { false };
    std::atomic<bool> alignRunning { false };
    std::unique_ptr<std::thread> alignThread;

    // Top bar
    juce::TextEditor searchBox;
    juce::TextButton importTabButton;
    juce::TextButton loadDemoButton;
    juce::ComboBox trackBox;
    juce::TextButton layoutToggleButton;
    juce::TextButton themeToggleButton;
    juce::TextButton zoomOutButton;
    juce::Label zoomLabel;
    juce::TextButton zoomInButton;
    juce::TextButton toggleSyncPanelButton;

    // Left library sidebar
    juce::Label libraryHeaderLabel;
    juce::ToggleButton favoritesOnlyToggle;
    juce::ListBox libraryListBox;
    juce::TextButton favSongButton;
    juce::TextButton removeSongButton;
    juce::Label externalLinksHeader;
    juce::TextButton songsterrLinkButton;
    juce::TextButton ugLinkButton;
    juce::TextButton youtubeSearchLinkButton;

    // Right Source & SyncMap panel
    juce::Label sourceHeaderLabel;
    juce::ComboBox clockModeBox;
    juce::TextButton loadLocalAudioButton;
    juce::TextButton alignAudioButton;
    juce::TextEditor youtubeUrlBox;
    juce::TextButton loadYouTubeButton;

    juce::Label syncHeaderLabel;
    juce::TextButton addSyncPointButton;
    juce::TextButton undoSyncButton;
    juce::TextButton redoSyncButton;
    juce::TextButton saveSyncButton;
    juce::Label leadInLabel;
    juce::Slider leadInSlider;
    juce::TextEditor syncPointsPreview;

    juce::Label rigAssocHeaderLabel;
    juce::ComboBox linkedSceneBox;
    juce::TextButton loadLinkedSceneButton;

    // Bottom OmniTabs transport bar
    juce::TextButton playPauseButton;
    juce::TextButton stopButton;
    juce::Label speedLabel;
    juce::Slider speedSlider;
    juce::ToggleButton loopToggle;
    juce::Label loopALabel;
    juce::TextEditor loopAEditor;
    juce::Label loopBLabel;
    juce::TextEditor loopBEditor;
    juce::ToggleButton speedTrainerToggle;
    juce::Label timeReadoutLabel;
    juce::Label statusLabel;
};

} // namespace omnitube::ui
