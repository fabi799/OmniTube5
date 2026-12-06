# Pinned dependency resolution for OmniTube 5
# JUCE 9.0.6 exact commit audited in DECISIONS.md (ADR-0001) and THIRD_PARTY_LICENSES.md

set(OMNITUBE_JUCE_GIT_REPOSITORY "https://github.com/juce-framework/JUCE.git" CACHE STRING "JUCE git repository URL")
set(OMNITUBE_JUCE_GIT_TAG "654bdbc7a9db0dae90849b44abe91f339e9f0768" CACHE STRING "Pinned JUCE 9.0.6 commit SHA")
set(OMNITUBE_JUCE_DIR "" CACHE PATH "Optional local JUCE 9.0.6 source directory for offline builds (e.g. ./references/JUCE)")

# Use JUCE modules directly without bootstrapping juceaide (avoids upstream JUCE 9.0.6
# juceaide ANSI/UTF-8 argv bug on Windows paths containing non-ASCII characters).
set(JUCE_MODULES_ONLY ON CACHE BOOL "Configure JUCE modules without juceaide helper" FORCE)

if(OMNITUBE_JUCE_DIR)
    if(NOT EXISTS "${OMNITUBE_JUCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "OMNITUBE_JUCE_DIR ('${OMNITUBE_JUCE_DIR}') does not contain CMakeLists.txt")
    endif()
    message(STATUS "OmniTube5: Using local JUCE directory: ${OMNITUBE_JUCE_DIR}")
    add_subdirectory("${OMNITUBE_JUCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/juce-local-build" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    message(STATUS "OmniTube5: Fetching pinned JUCE (${OMNITUBE_JUCE_GIT_TAG}) via FetchContent")
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY "${OMNITUBE_JUCE_GIT_REPOSITORY}"
        GIT_TAG "${OMNITUBE_JUCE_GIT_TAG}"
        GIT_SHALLOW FALSE
    )
    FetchContent_MakeAvailable(JUCE)
endif()
