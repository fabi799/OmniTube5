# Pinned dependency resolution for OmniTube 5
# JUCE 9.0.6 exact commit audited in DECISIONS.md (ADR-0001) and THIRD_PARTY_LICENSES.md
# alphaTab 1.9.0 and Microsoft.Web.WebView2 1.0.2903.40 audited in ADR-0004 and docs/OMNITABS_REFERENCES.md

set(OMNITUBE_JUCE_GIT_REPOSITORY "https://github.com/juce-framework/JUCE.git" CACHE STRING "JUCE git repository URL")
set(OMNITUBE_JUCE_GIT_TAG "654bdbc7a9db0dae90849b44abe91f339e9f0768" CACHE STRING "Pinned JUCE 9.0.6 commit SHA")
set(OMNITUBE_JUCE_DIR "" CACHE PATH "Optional local JUCE 9.0.6 source directory for offline builds (e.g. ./references/JUCE)")

set(OMNITUBE_WEBVIEW2_DIR "" CACHE PATH "Optional local extracted Microsoft.Web.WebView2 1.0.2903.40 directory")
set(OMNITUBE_ALPHATAB_DIR "" CACHE PATH "Optional local extracted @coderline/alphatab 1.9.0 directory (containing package/dist)")

# Use JUCE modules directly without bootstrapping juceaide (avoids upstream JUCE 9.0.6
# juceaide ANSI/UTF-8 argv bug on Windows paths containing non-ASCII characters).
set(JUCE_MODULES_ONLY ON CACHE BOOL "Configure JUCE modules without juceaide helper" FORCE)

include(FetchContent)

if(OMNITUBE_JUCE_DIR)
    if(NOT EXISTS "${OMNITUBE_JUCE_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "OMNITUBE_JUCE_DIR ('${OMNITUBE_JUCE_DIR}') does not contain CMakeLists.txt")
    endif()
    message(STATUS "OmniTube5: Using local JUCE directory: ${OMNITUBE_JUCE_DIR}")
    add_subdirectory("${OMNITUBE_JUCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/juce-local-build" EXCLUDE_FROM_ALL)
else()
    message(STATUS "OmniTube5: Fetching pinned JUCE (${OMNITUBE_JUCE_GIT_TAG}) via FetchContent")
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY "${OMNITUBE_JUCE_GIT_REPOSITORY}"
        GIT_TAG "${OMNITUBE_JUCE_GIT_TAG}"
        GIT_SHALLOW FALSE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------------------
# Microsoft.Web.WebView2 1.0.2903.40 (Windows x64 headers + static loader)
# ---------------------------------------------------------------------------
if(WIN32)
    set(_omnitube_local_wv2 "${CMAKE_CURRENT_SOURCE_DIR}/references/omnitabs/vendor/Microsoft.Web.WebView2.1.0.2903.40")
    if(OMNITUBE_WEBVIEW2_DIR AND EXISTS "${OMNITUBE_WEBVIEW2_DIR}/build/native/include/WebView2.h")
        set(OMNITUBE_WEBVIEW2_ROOT "${OMNITUBE_WEBVIEW2_DIR}")
        message(STATUS "OmniTube5: Using OMNITUBE_WEBVIEW2_DIR: ${OMNITUBE_WEBVIEW2_ROOT}")
    elseif(EXISTS "${_omnitube_local_wv2}/build/native/include/WebView2.h")
        set(OMNITUBE_WEBVIEW2_ROOT "${_omnitube_local_wv2}")
        message(STATUS "OmniTube5: Using local WebView2 SDK: ${OMNITUBE_WEBVIEW2_ROOT}")
    else()
        message(STATUS "OmniTube5: Fetching pinned Microsoft.Web.WebView2 1.0.2903.40 via FetchContent")
        FetchContent_Declare(
            webview2_sdk
            URL "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.2903.40"
            URL_HASH SHA256=ef128016dd1e51c59178c827ed5b8aa3322c57afa8675d930f8109505542ad74
            DOWNLOAD_NAME "Microsoft.Web.WebView2.1.0.2903.40.zip"
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(webview2_sdk)
        set(OMNITUBE_WEBVIEW2_ROOT "${webview2_sdk_SOURCE_DIR}")
    endif()
    set(OMNITUBE_WEBVIEW2_INCLUDE_DIR "${OMNITUBE_WEBVIEW2_ROOT}/build/native/include")
    set(OMNITUBE_WEBVIEW2_STATIC_LIB "${OMNITUBE_WEBVIEW2_ROOT}/build/native/x64/WebView2LoaderStatic.lib")
endif()

# ---------------------------------------------------------------------------
# @coderline/alphatab 1.9.0 (browser bundle + Bravura SMuFL + sonivox.sf2)
# ---------------------------------------------------------------------------
set(_omnitube_local_alphatab "${CMAKE_CURRENT_SOURCE_DIR}/references/omnitabs/vendor/alphatab-1.9.0")
if(OMNITUBE_ALPHATAB_DIR AND EXISTS "${OMNITUBE_ALPHATAB_DIR}/dist/alphaTab.min.js")
    set(OMNITUBE_ALPHATAB_DIST_DIR "${OMNITUBE_ALPHATAB_DIR}/dist")
elseif(OMNITUBE_ALPHATAB_DIR AND EXISTS "${OMNITUBE_ALPHATAB_DIR}/package/dist/alphaTab.min.js")
    set(OMNITUBE_ALPHATAB_DIST_DIR "${OMNITUBE_ALPHATAB_DIR}/package/dist")
elseif(EXISTS "${_omnitube_local_alphatab}/package/dist/alphaTab.min.js")
    set(OMNITUBE_ALPHATAB_DIST_DIR "${_omnitube_local_alphatab}/package/dist")
else()
    message(STATUS "OmniTube5: Fetching pinned @coderline/alphatab 1.9.0 via FetchContent")
    FetchContent_Declare(
        alphatab_pkg
        URL "https://registry.npmjs.org/@coderline/alphatab/-/alphatab-1.9.0.tgz"
        URL_HASH SHA256=e9e9b795f9803fda6cf00c0e6c8cb412c6e1033fb7979fc1bc40c1e1ecccaf35
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(alphatab_pkg)
    if(EXISTS "${alphatab_pkg_SOURCE_DIR}/dist/alphaTab.min.js")
        set(OMNITUBE_ALPHATAB_DIST_DIR "${alphatab_pkg_SOURCE_DIR}/dist")
    else()
        set(OMNITUBE_ALPHATAB_DIST_DIR "${alphatab_pkg_SOURCE_DIR}/package/dist")
    endif()
endif()
message(STATUS "OmniTube5: Using alphaTab 1.9.0 dist: ${OMNITUBE_ALPHATAB_DIST_DIR}")

# ---------------------------------------------------------------------------
# Verified single realistic MIT SoundFont for OmniTabs (OT-18: FluidR3_GM.sf2 v3.1 Stereo PCM)
# ---------------------------------------------------------------------------
set(_omnitube_local_sf_dir "${CMAKE_CURRENT_SOURCE_DIR}/references/omnitabs/vendor/soundfonts")
set(_omnitube_sf_cache_dir "${CMAKE_BINARY_DIR}/_deps/omnitabs_soundfonts")
file(MAKE_DIRECTORY "${_omnitube_sf_cache_dir}")

function(_omnitube_resolve_soundfont out_var filename url expected_sha256)
    if(EXISTS "${_omnitube_local_sf_dir}/${filename}")
        set(${out_var} "${_omnitube_local_sf_dir}/${filename}" PARENT_SCOPE)
    elseif(EXISTS "${_omnitube_sf_cache_dir}/${filename}")
        set(${out_var} "${_omnitube_sf_cache_dir}/${filename}" PARENT_SCOPE)
    else()
        message(STATUS "OmniTube5: Downloading pinned MIT SoundFont asset ${filename}...")
        file(DOWNLOAD "${url}" "${_omnitube_sf_cache_dir}/${filename}"
            EXPECTED_HASH SHA256=${expected_sha256}
            TLS_VERIFY ON
            STATUS _dl_status
        )
        list(GET _dl_status 0 _dl_code)
        if(NOT _dl_code EQUAL 0)
            message(WARNING "OmniTube5: Optional SoundFont ${filename} download failed (${_dl_status}); falling back to sonivox.sf2")
            set(${out_var} "" PARENT_SCOPE)
        else()
            set(${out_var} "${_omnitube_sf_cache_dir}/${filename}" PARENT_SCOPE)
        endif()
    endif()
endfunction()

_omnitube_resolve_soundfont(OMNITUBE_SF_FLUIDR3_GM
    "FluidR3_GM.sf2"
    "https://github.com/pianobooster/fluid-soundfont/releases/download/v3.1/FluidR3_GM.sf2"
    "74594e8f4250680adf590507a306655a299935343583256f3b722c48a1bc1cb0"
)
if(EXISTS "${_omnitube_local_sf_dir}/FluidR3_GM_License.md")
    set(OMNITUBE_SF_FLUIDR3_GM_LICENSE "${_omnitube_local_sf_dir}/FluidR3_GM_License.md")
else()
    set(OMNITUBE_SF_FLUIDR3_GM_LICENSE "")
endif()
