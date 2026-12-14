#pragma once

#include "ai/LocalComputeService.h"
#include "ai/StemSetManager.h"
#include "audio/AudioEngine.h"
#include "core/AppPaths.h"
#include "core/AppSettings.h"
#include "omnitabs/BulkLibraryImporter.h"
#include "omnitabs/LocalAudioAligner.h"
#include "omnitabs/SceneAutomation.h"
#include "omnitabs/SongLibrary.h"
#include "omnitabs/SongsterrClient.h"
#include "omnitabs/SongsterrHttpClient.h"
#include "omnitabs/SoundFontManager.h"
#include "omnitabs/SyncMap.h"
#include "omnitabs/TabSearchProviders.h"
#include "omnitabs/TrackMixerModel.h"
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

    void onModuleActivated(bool headlessCaptureMode = false);
    void onModuleDeactivated();
    void refreshSceneAssociations();
    void notifyManualSceneOverride(const juce::String& sceneId);

    void paint(juce::Graphics& g) override;
    void resized() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    std::function<void(const juce::String& sceneId)> onLoadSceneRequested;
    std::function<bool(const juce::String& sceneId,
                       const omnitabs::PreloadedScenePayload* preloaded,
                       juce::String& outError)> onAutomatedSceneLoadRequested;

private:
    enum class RightPanelTab { mixer = 0, soundfont = 1, sync = 2, automation = 3 };
    enum class LibraryFilter { all = 0, favorites = 1, queue = 2, missing = 3 };

    class TrackMixerRow;
    class SongsterrSearchWindow;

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
    void loadDemoFixture(bool quartet4Track = false);
    void importScoresViaChooser();
    void importDirectoryViaChooser(omnitabs::BulkImportMode mode);
    void importZipViaChooser();
    void showBulkLibraryMoreMenu();
    void importScoreFile(const juce::File& file);
    void startBackgroundBulkImport(std::function<omnitabs::BulkImportSummary(omnitabs::SongLibrary&, const std::atomic<bool>&)> job,
                                   const juce::String& label);
    void cancelBulkImportIfRunning();

    void openSongsterrSearchWindow();
    void startSongsterrSearch(const juce::String& query);
    void startSongsterrImport(int64_t songId, bool forceRefresh);
    void cancelSongsterrIfRunning();
    void triggerPendingSongsterrConversion();
    void handleSongsterrConvertedEvent(const juce::DynamicObject& obj);

    void selectLocalAudioViaChooser();
    void applyYouTubeUrlOrId();
    void runAssistedLocalAlignment();
    void cancelAlignmentIfRunning();
    void runLocalStemSeparation();
    void cancelStemSeparationIfRunning();
    void setUseStemsPlayback(bool useStems);
    void refreshStemUi();

    void setRightPanelTab(RightPanelTab tab);
    void rebuildMixerRows();
    void pushFullMixToWebAndSave();
    void refreshSoundFontSelector();
    void refreshSoundFontDiagnostics();
    void importLocalSoundFontViaChooser();

    void setClockMode(omnitabs::SyncClockMode mode);
    void togglePlayPause();
    void stopPlayback();
    void applyLoopToEngine();
    void applySpeedToEngine(double speed);
    void pushSyncMapToWeb();
    void addSyncPointAtCurrentPosition();
    void refreshSyncPointsLabel();
    void rearmSceneAutomation();
    void evaluateSceneAutomation(uint64_t generation, double mediaTimeMs, bool isPlaying, double playbackSpeed);
    void executeSceneCue(const omnitabs::SceneCue& cue, const omnitabs::PreloadedScenePayload* preloaded);
    void refreshAutomationUi();
    void updateStatus(const juce::String& msg);

    AppPaths appPaths;
    AudioEngine& audioEngine;
    SceneManager& sceneManager;

    omnitabs::SongLibrary library;
    omnitabs::SoundFontManager soundFontManager;
    omnitabs::TrackMixerModel mixerModel;
    omnitabs::SyncMap activeSyncMap;
    omnitabs::TransportCoordinator transport;
    omnitabs::SceneAutomationDocument sceneAutomationDoc;
    omnitabs::SceneAutomationEngine sceneAutomationEngine;
    ai::StemSetManager stemSetManager;
    ai::LocalComputeService stemComputeService;
    std::optional<ai::StemSetRecord> activeStemSet;
    bool useStemsPlayback = false;
    int selectedCueIndex = -1;

    std::vector<omnitabs::SongLibraryEntry> filteredEntries;
    std::vector<omnitabs::SongQueueEntry> filteredQueueEntries;
    std::optional<omnitabs::SongLibraryEntry> currentSong;
    std::vector<SceneRecord> cachedScenes;

    bool moduleActive = false;
    bool webViewInitialized = false;
    bool webPageReady = false;
    bool isDarkScoreTheme = true;
    bool isHorizontalLayout = false;
    bool showRightPanel = true;
    RightPanelTab activeRightTab = RightPanelTab::mixer;
    LibraryFilter activeLibraryFilter = LibraryFilter::all;

    double currentZoom = 1.0;
    double lastWebMediaTimeMs = 0.0;
    int lastClickedBarIndex = 0;
    double lastClickedBarPosition = 0.0;
    int lastSfLoadTimeMs = 0;
    int lastSynthSampleRate = 44100;
    juce::String lastSfLoadStatus { "Listo (pendiente de abrir WebView2)" };

    std::mutex activeScoreMutex;
    std::vector<std::byte> activeScoreBytes;
    uint64_t activeScoreNonce = 0;
    uint64_t soundFontNonce = 0;
    bool pendingScoreLoad = false;
    juce::String statusMessage;

    std::unique_ptr<juce::WebBrowserComponent> webView;
    std::unique_ptr<juce::FileChooser> activeChooser;
    std::unique_ptr<SongsterrSearchWindow> songsterrWindow;

    // Background threads (DTW aligner + bulk importer + optional Songsterr fetcher)
    std::atomic<bool> alignCancelFlag { false };
    std::atomic<bool> alignRunning { false };
    std::unique_ptr<std::thread> alignThread;

    std::atomic<bool> bulkCancelFlag { false };
    std::atomic<bool> bulkRunning { false };
    std::unique_ptr<std::thread> bulkThread;

    std::atomic<bool> stemCancelFlag { false };
    std::atomic<bool> stemRunning { false };
    std::unique_ptr<std::thread> stemThread;

    std::atomic<bool> songsterrCancelFlag { false };
    std::atomic<bool> songsterrRunning { false };
    std::unique_ptr<std::thread> songsterrThread;
    std::mutex pendingSongsterrMutex;
    std::string pendingSongsterrPayloadJson;
    std::optional<omnitabs::SongsterrFetchResult> pendingSongsterrResult;
    uint64_t pendingSongsterrRequestId = 0;
    bool pendingSongsterrConvert = false;

    // Top bar
    juce::TextEditor searchBox;
    juce::TextButton loadDemoButton;
    juce::TextButton loadQuartetButton;
    juce::TextButton songsterrSearchButton;
    juce::ComboBox trackBox;
    juce::TextButton layoutToggleButton;
    juce::TextButton themeToggleButton;
    juce::TextButton zoomOutButton;
    juce::Label zoomLabel;
    juce::TextButton zoomInButton;
    juce::TextButton toggleRightPanelButton;

    // Left library sidebar + bulk import
    juce::Label libraryHeaderLabel;
    juce::TextButton importFilesButton;
    juce::TextButton importFolderButton;
    juce::TextButton importZipButton;
    juce::TextButton moreLibraryButton;
    juce::TextButton filterAllBtn;
    juce::TextButton filterFavBtn;
    juce::TextButton filterQueueBtn;
    juce::TextButton filterMissingBtn;
    juce::ListBox libraryListBox;
    juce::TextButton favSongButton;
    juce::TextButton removeSongButton;
    juce::Label externalLinksHeader;
    juce::TextButton songsterrLinkButton;
    juce::TextButton ugLinkButton;
    juce::TextButton youtubeSearchLinkButton;

    // Right panel tab switcher
    juce::TextButton rightTabMixerBtn;
    juce::TextButton rightTabSoundBtn;
    juce::TextButton rightTabSyncBtn;
    juce::TextButton rightTabAutoBtn;

    // Right Tab 1: Real Track Mixer
    juce::Label mixerModeBanner;
    juce::Label masterSynthVolLabel;
    juce::Slider masterSynthVolSlider;
    juce::Label externalVolLabel;
    juce::Slider externalVolSlider;
    juce::TextButton mixNoLeadBtn;
    juce::TextButton mixSoloAccompBtn;
    juce::TextButton mixMuteAllBtn;
    juce::TextButton mixRestoreBtn;
    juce::TextButton playThisTrackBtn;
    juce::ToggleButton useStemsToggle;
    juce::TextButton stemNoGuitarBtn;
    juce::TextButton stemSoloGuitarBtn;
    juce::TextButton stemNoVocalsBtn;
    juce::TextButton stemSoloDrumsBtn;
    juce::TextButton stemRestoreBtn;
    juce::Label stemNoticeLabel;
    juce::Viewport mixerViewport;
    juce::Component mixerListContainer;
    std::vector<std::unique_ptr<TrackMixerRow>> mixerRows;

    // Right Tab 2: SoundFont Manager & Diagnostics
    juce::Label sfHeaderLabel;
    juce::ComboBox soundFontBox;
    juce::TextButton importSfButton;
    juce::TextButton fallbackSfButton;
    juce::TextEditor sfDiagnosticsBox;

    // Right Tab 3: Source, SyncMap & Rig Association (preserved working flow)
    juce::Label sourceHeaderLabel;
    juce::ComboBox clockModeBox;
    juce::TextButton loadLocalAudioButton;
    juce::TextButton alignAudioButton;
    juce::TextButton separateStemsButton;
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

    // Right Tab 4: Scene Automation per Song & Bar Occurrence (02_SCENE_AUTOMATION_SPEC)
    juce::Label autoHeaderLabel;
    juce::ToggleButton autoEnableToggle;
    juce::TextButton autoPanicOffButton;
    juce::ComboBox autoOverrideBox;
    juce::ComboBox autoSeekPolicyBox;
    juce::Label autoStatusBanner;
    juce::ComboBox autoCueSceneBox;
    juce::ComboBox autoCueActionBox;
    juce::Label autoPreRollLabel;
    juce::Slider autoPreRollSlider;
    juce::TextButton autoAddCueButton;
    juce::TextButton autoTestCueButton;
    juce::TextButton autoDupCueButton;
    juce::TextButton autoDelCueButton;
    juce::TextButton autoUndoButton;
    juce::TextButton autoRedoButton;
    juce::TextButton autoSaveButton;
    juce::ComboBox autoCueSelectBox;
    juce::TextEditor autoCueListPreview;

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
