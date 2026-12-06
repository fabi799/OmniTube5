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

# ---------------------------------------------------------------------------
# omnitube_core — Decoupled non-UI engine, persistence, recovery, and locators
# ---------------------------------------------------------------------------
add_library(omnitube_core STATIC
    src/core/AudioMath.h
    src/core/AppPaths.h
    src/core/AppPaths.cpp
    src/core/RecoveryJournal.h
    src/core/RecoveryJournal.cpp
    src/amplitube/AmpliTubeLocator.h
    src/amplitube/AmpliTubeLocator.cpp
    src/audio/AudioEngine.h
    src/audio/AudioEngine.cpp
)

target_include_directories(omnitube_core
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_compile_definitions(omnitube_core
    PUBLIC
        JUCE_WASAPI=1
        JUCE_DIRECTSOUND=1
        JUCE_ASIO=${OMNITUBE_ASIO_ENABLED_INT}
        JUCE_ASIO_USE_EXTERNAL_SDK=0
        JUCE_PLUGINHOST_VST3=1
        JUCE_PLUGINHOST_VST=0
        JUCE_PLUGINHOST_AU=0
        JUCE_PLUGINHOST_LV2=0
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODAL_LOOPS_PERMITTED=0
)

target_link_libraries(omnitube_core
    PUBLIC
        juce::juce_core
        juce::juce_cryptography
        juce::juce_data_structures
        juce::juce_events
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_processors
)

if(WIN32)
    target_link_libraries(omnitube_core PUBLIC Shell32 Ole32)
endif()

# ---------------------------------------------------------------------------
# OmniTube5 — Native Windows x64 Desktop Workstation GUI
# ---------------------------------------------------------------------------
juce_add_gui_app(OmniTube5
    PRODUCT_NAME "OmniTube 5"
    COMPANY_NAME "OmniTube5"
    VERSION "${OMNITUBE_VERSION_MAJOR}.${OMNITUBE_VERSION_MINOR}.${OMNITUBE_VERSION_PATCH}"
)

target_sources(OmniTube5
    PRIVATE
        src/main.cpp
        src/ui/OmniLookAndFeel.h
        src/ui/OmniLookAndFeel.cpp
        src/ui/MainComponent.h
        src/ui/MainComponent.cpp
        src/ui/MainWindow.h
        src/ui/MainWindow.cpp
)

target_link_libraries(OmniTube5
    PRIVATE
        omnitube_core
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------------------
# OmniTube5Tests — Automated deterministic unit tests (CTest)
# ---------------------------------------------------------------------------
if(OMNITUBE_BUILD_TESTS)
    enable_testing()

    juce_add_console_app(OmniTube5Tests
        PRODUCT_NAME "OmniTube5Tests"
    )

    target_sources(OmniTube5Tests
        PRIVATE
            tests/TestMain.cpp
            tests/CoreTests.cpp
    )

    target_link_libraries(OmniTube5Tests
        PRIVATE
            omnitube_core
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    add_test(NAME OmniTube5CoreTests COMMAND OmniTube5Tests)
endif()
