cmake_minimum_required(VERSION 3.22)

# Single source of truth for version (PROJECT_SPEC.md §27.2)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" OMNITUBE_VERSION_RAW)
string(STRIP "${OMNITUBE_VERSION_RAW}" OMNITUBE_VERSION_STRING)

if(OMNITUBE_VERSION_STRING MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)")
    set(OMNITUBE_VERSION_MAJOR "${CMAKE_MATCH_1}")
    set(OMNITUBE_VERSION_MINOR "${CMAKE_MATCH_2}")
    set(OMNITUBE_VERSION_PATCH "${CMAKE_MATCH_3}")
else()
    message(FATAL_ERROR "Invalid VERSION file format: '${OMNITUBE_VERSION_STRING}'. Expected MAJOR.MINOR.PATCH[-suffix].")
endif()

# JUCE 9.0.6 requires both C and CXX languages enabled in the top-level project()
project(OmniTube5
    VERSION ${OMNITUBE_VERSION_MAJOR}.${OMNITUBE_VERSION_MINOR}.${OMNITUBE_VERSION_PATCH}
    LANGUAGES C CXX
)

# Fix CMake double-encoding of Spanish MSVC /showIncludes prefix under UTF-8 console
# so Ninja reliably tracks all .h dependencies without stale object ABI mismatches.
if(MSVC AND CMAKE_CL_SHOWINCLUDES_PREFIX MATCHES "inclusi.*del archivo:")
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "Nota: inclusión del archivo: ")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(OMNITUBE_ENABLE_ASIO
    "Enable Steinberg ASIO via JUCE 9.0.6 bundled headers (GPL-3.0 / Steinberg ASIO license)"
    OFF
)
option(OMNITUBE_BUILD_TESTS
    "Build automated deterministic unit tests (OmniTube5Tests)"
    ON
)

if(OMNITUBE_ENABLE_ASIO)
    set(OMNITUBE_ASIO_ENABLED_INT 1)
else()
    set(OMNITUBE_ASIO_ENABLED_INT 0)
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/Dependencies.cmake")

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core/OmniTubeVersion.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/OmniTubeVersion.h"
    @ONLY
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/omnitube5.ico"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/omnitube5.ico"
    COPYONLY
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/resources/OmniTube5.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/OmniTube5.rc"
    @ONLY
)

# ---------------------------------------------------------------------------
# omnitube_core — Decoupled non-UI engine, persistence, recovery, and locators
# ---------------------------------------------------------------------------
add_library(omnitube_core STATIC
    src/core/AudioMath.h
    src/core/AppPaths.h
    src/core/AppPaths.cpp
    src/core/AppSettings.h
    src/core/AppSettings.cpp
    src/core/RecoveryJournal.h
    src/core/RecoveryJournal.cpp
    src/amplitube/AmpliTubeLocator.h
    src/amplitube/AmpliTubeLocator.cpp
    src/amplitube/PresetBackup.h
    src/amplitube/PresetBackup.cpp
    src/amplitube/StandaloneLauncher.h
    src/amplitube/StandaloneLauncher.cpp
    src/amplitube/Vst3PluginHost.h
    src/amplitube/Vst3PluginHost.cpp
    src/scenes/SceneManager.h
    src/scenes/SceneManager.cpp
    src/tuner/TuningDefinitions.h
    src/tuner/TuningDefinitions.cpp
    src/tuner/OmniTuneEngine.h
    src/tuner/OmniTuneEngine.cpp
    src/practice/MetronomeEngine.h
    src/practice/MetronomeEngine.cpp
    src/practice/BackingTrackPlayer.h
    src/practice/BackingTrackPlayer.cpp
    src/practice/SessionRecorder.h
    src/practice/SessionRecorder.cpp
    src/practice/PracticeSessionTracker.h
    src/practice/PracticeSessionTracker.cpp
    src/tonelab/ToneLabAnalyzer.h
    src/tonelab/ToneLabAnalyzer.cpp
    src/tonelab/IntonationAndTension.h
    src/tonelab/IntonationAndTension.cpp
    src/tonelab/GuitarProfileManager.h
    src/tonelab/GuitarProfileManager.cpp
    src/advanced/LooperEngine.h
    src/advanced/LooperEngine.cpp
    src/advanced/ReampEngine.h
    src/advanced/ReampEngine.cpp
    src/advanced/MidiControllerManager.h
    src/advanced/MidiControllerManager.cpp
    src/advanced/MusicTheoryEngine.h
    src/advanced/MusicTheoryEngine.cpp
    src/advanced/PracticeMetricsAnalyzer.h
    src/advanced/PracticeMetricsAnalyzer.cpp
    src/updater/UpdateManager.h
    src/updater/UpdateManager.cpp
    src/omnitabs/ScoreImporter.h
    src/omnitabs/ScoreImporter.cpp
    src/omnitabs/SyncMap.h
    src/omnitabs/SyncMap.cpp
    src/omnitabs/SongLibrary.h
    src/omnitabs/SongLibrary.cpp
    src/omnitabs/TabSearchProviders.h
    src/omnitabs/TabSearchProviders.cpp
    src/omnitabs/TransportCoordinator.h
    src/omnitabs/TransportCoordinator.cpp
    src/omnitabs/LocalAudioAligner.h
    src/omnitabs/LocalAudioAligner.cpp
    src/omnitabs/SoundFontManager.h
    src/omnitabs/SoundFontManager.cpp
    src/omnitabs/TrackMixerModel.h
    src/omnitabs/TrackMixerModel.cpp
    src/omnitabs/BulkLibraryImporter.h
    src/omnitabs/BulkLibraryImporter.cpp
    src/omnitabs/SongsterrHttpClient.h
    src/omnitabs/SongsterrHttpClient.cpp
    src/omnitabs/SongsterrClient.h
    src/omnitabs/SongsterrClient.cpp
    src/omnitabs/SceneAutomation.h
    src/omnitabs/SceneAutomation.cpp
    src/ai/LocalModelManager.h
    src/ai/LocalModelManager.cpp
    src/ai/LocalComputeService.h
    src/ai/LocalComputeService.cpp
    src/ai/StemSetManager.h
    src/ai/StemSetManager.cpp
    src/audio/StemPlayer.h
    src/audio/StemPlayer.cpp
    src/audio/AudioEngine.h
    src/audio/AudioEngine.cpp
    third_party/pitch-detector-tuner/PitchDetector.h
    third_party/pitch-detector-tuner/WindowedCorrelation.h
    third_party/pitch-detector-tuner/SignalConditioner.h
    third_party/pitch-detector-tuner/YinPitchDetector.h
    third_party/pitch-detector-tuner/YinPitchDetector.cpp
    third_party/pitch-detector-tuner/MpmPitchDetector.h
    third_party/pitch-detector-tuner/MpmPitchDetector.cpp
)

target_include_directories(omnitube_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_SOURCE_DIR}/third_party/pitch-detector-tuner"
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_compile_options(omnitube_core
    PUBLIC
        $<$<CXX_COMPILER_ID:MSVC>:/utf-8 /bigobj /W3>
)

target_compile_definitions(omnitube_core
    PUBLIC
        JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1
        JUCE_APPLICATION_NAME_STRING="OmniTube 5"
        JUCE_APPLICATION_VERSION_STRING="${OMNITUBE_VERSION_STRING}"
        JUCE_WASAPI=1
        JUCE_DIRECTSOUND=1
        JUCE_ASIO=${OMNITUBE_ASIO_ENABLED_INT}
        JUCE_ASIO_USE_EXTERNAL_SDK=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_VST=0
        JUCE_PLUGINHOST_AU=0
        JUCE_PLUGINHOST_LV2=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODAL_LOOPS_PERMITTED=0
    PRIVATE
        JUCE_WEB_BROWSER=0
)

target_link_libraries(omnitube_core
    PUBLIC
        juce::juce_core
        juce::juce_cryptography
        juce::juce_data_structures
        juce::juce_events
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_processors
)

if(WIN32)
    target_link_libraries(omnitube_core PUBLIC Shell32 Ole32 Bcrypt Advapi32 Winhttp)
endif()

# ---------------------------------------------------------------------------
# OmniTube5 — Native Windows x64 Desktop Workstation GUI
# ---------------------------------------------------------------------------
add_executable(OmniTube5 WIN32
    src/main.cpp
    src/ui/DesignSystem.h
    src/ui/OmniLookAndFeel.h
    src/ui/OmniLookAndFeel.cpp
    src/ui/StudioWidgets.h
    src/ui/StudioWidgets.cpp
    src/ui/DashboardComponent.h
    src/ui/DashboardComponent.cpp
    src/ui/MainComponent.h
    src/ui/MainComponent.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/MySoundsComponent.h
    src/ui/MySoundsComponent.cpp
    src/ui/OmniTuneComponent.h
    src/ui/OmniTuneComponent.cpp
    src/ui/PracticeComponent.h
    src/ui/PracticeComponent.cpp
    src/ui/ToneLabComponent.h
    src/ui/ToneLabComponent.cpp
    src/ui/StudioAndTheoryComponent.h
    src/ui/StudioAndTheoryComponent.cpp
    src/ui/PluginEditorWindow.h
    src/ui/PluginEditorWindow.cpp
    src/ui/SettingsComponent.h
    src/ui/SettingsComponent.cpp
    src/ui/OmniTabsComponent.h
    src/ui/OmniTabsComponent.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/generated/OmniTube5.rc"
)

target_compile_definitions(OmniTube5
    PRIVATE
        JUCE_STANDALONE_APPLICATION=1
        JUCE_WEB_BROWSER=1
        JUCE_USE_WIN_WEBVIEW2=1
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
)

if(WIN32)
    configure_file(
        "${OMNITUBE_WEBVIEW2_STATIC_LIB}"
        "${CMAKE_CURRENT_BINARY_DIR}/generated/WebView2LoaderStatic.lib"
        COPYONLY
    )
    target_include_directories(OmniTube5
        PRIVATE
            "${OMNITUBE_WEBVIEW2_INCLUDE_DIR}"
    )
    target_link_libraries(OmniTube5
        PRIVATE
            "generated/WebView2LoaderStatic"
            Shlwapi
            Version
    )
endif()

target_link_libraries(OmniTube5
    PRIVATE
        omnitube_core
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_audio_utils
)

# Stage local OmniTabs web frontend + pinned alphaTab 1.9.0 assets next to OmniTube5.exe
add_custom_command(TARGET OmniTube5 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/font"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/soundfont"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/assets/omnitabs" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_ALPHATAB_DIST_DIR}/alphaTab.min.js" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/alphaTab.min.js"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_ALPHATAB_DIST_DIR}/alphaTab.worker.min.mjs" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/alphaTab.worker.min.mjs"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_ALPHATAB_DIST_DIR}/alphaTab.worklet.min.mjs" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/alphaTab.worklet.min.mjs"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_ALPHATAB_DIST_DIR}/font/Bravura.woff2" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/font/Bravura.woff2"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_ALPHATAB_DIST_DIR}/font/Bravura-OFL.txt" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/font/Bravura-OFL.txt"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_ALPHATAB_DIST_DIR}/soundfont/sonivox.sf2" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/soundfont/sonivox.sf2"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_ALPHATAB_DIST_DIR}/soundfont/LICENSE" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/soundfont/LICENSE"
    COMMENT "Staging OmniTabs assets (alphaTab 1.9.0 + Bravura + SoundFonts)"
)

if(OMNITUBE_SF_FLUIDR3 AND EXISTS "${OMNITUBE_SF_FLUIDR3}")
    add_custom_command(TARGET OmniTube5 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_SF_FLUIDR3}" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/soundfont/FluidR3Mono_GM.sf3"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_SF_FLUIDR3_LICENSE}" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/soundfont/FluidR3Mono_License.md"
    )
endif()

if(OMNITUBE_SF_MSBASIC AND EXISTS "${OMNITUBE_SF_MSBASIC}")
    add_custom_command(TARGET OmniTube5 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_SF_MSBASIC}" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/soundfont/MS_Basic.sf3"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OMNITUBE_SF_MSBASIC_LICENSE}" "$<TARGET_FILE_DIR:OmniTube5>/omnitabs_assets/vendor/soundfont/MS_Basic_License.md"
    )
endif()

# Stage local-first AI worker script next to OmniTube5.exe (zero weights bundled)
add_custom_command(TARGET OmniTube5 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:OmniTube5>/ai_worker"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/scripts/ai_worker.py" "$<TARGET_FILE_DIR:OmniTube5>/ai_worker/ai_worker.py"
)

# ---------------------------------------------------------------------------
# OmniTube5ScanWorker — Isolated out-of-process VST3 plugin scanner (§8.2)
# ---------------------------------------------------------------------------
add_executable(OmniTube5ScanWorker
    src/amplitube/scan_worker_main.cpp
)

target_compile_definitions(OmniTube5ScanWorker
    PRIVATE
        JUCE_STANDALONE_APPLICATION=0
        JUCE_WEB_BROWSER=0
)

target_link_libraries(OmniTube5ScanWorker
    PRIVATE
        omnitube_core
        juce::juce_gui_basics
)

add_dependencies(OmniTube5 OmniTube5ScanWorker)

# ---------------------------------------------------------------------------
# OmniTube5Tests — Automated deterministic unit tests (CTest)
# ---------------------------------------------------------------------------
if(OMNITUBE_BUILD_TESTS)
    enable_testing()

    add_executable(OmniTube5Tests
        tests/TestMain.cpp
        tests/CoreTests.cpp
    )

    target_compile_definitions(OmniTube5Tests
        PRIVATE
            JUCE_STANDALONE_APPLICATION=0
            JUCE_WEB_BROWSER=0
    )

    target_link_libraries(OmniTube5Tests
        PRIVATE
            omnitube_core
    )

    add_executable(OmniTube5AiTestWorker
        tests/AiTestWorkerMain.cpp
    )

    target_compile_definitions(OmniTube5AiTestWorker
        PRIVATE
            JUCE_STANDALONE_APPLICATION=0
            JUCE_WEB_BROWSER=0
    )

    target_link_libraries(OmniTube5AiTestWorker
        PRIVATE
            juce::juce_core
    )

    add_dependencies(OmniTube5Tests OmniTube5ScanWorker OmniTube5AiTestWorker)

    add_test(NAME OmniTube5CoreTests COMMAND OmniTube5Tests)

    # Local-only VST3 PoC probe (NOT registered in CTest so CI never depends on licensed AmpliTube)
    add_executable(OmniTube5Vst3Probe
        tests/Vst3ProbeMain.cpp
    )

    target_compile_definitions(OmniTube5Vst3Probe
        PRIVATE
            JUCE_STANDALONE_APPLICATION=0
            JUCE_WEB_BROWSER=0
    )

    target_link_libraries(OmniTube5Vst3Probe
        PRIVATE
            omnitube_core
            juce::juce_gui_basics
    )
endif()
