#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>
#include <cstdint>
#include <optional>
#include <vector>

namespace omnitube::omnitabs
{

struct SoundFontDescriptor
{
    juce::String id;           // "fluidr3_gm", "ms_basic", "fluidr3mono", "sonivox", or "user_<name>"
    juce::String displayName;
    juce::String tier;         // "Calidad HQ", "Calidad", "Equilibrado", "Ligero", "Usuario"
    juce::String format;       // "sf2" or "sf3"
    juce::String license;
    juce::String origin;
    juce::File file;
    int64_t sizeBytes = 0;
    int presetCount = 0;
    int sampleCount = 0;
    juce::String sha256Hex;
    bool builtIn = false;
    bool available = false;
};

struct SoundFontImportResult
{
    bool ok = false;
    juce::String errorMessage;
    SoundFontDescriptor descriptor;
};

class SoundFontManager
{
public:
    static constexpr int64_t kMaxSoundFontBytes = 512LL * 1024LL * 1024LL; // 512 MB safety ceiling
    static constexpr int kSchemaVersion = 1;

    SoundFontManager(const AppPaths& paths, const juce::File& bundledAssetsDir = {});

    void setBundledAssetsDir(const juce::File& dir);
    void refreshCatalog();

    [[nodiscard]] const std::vector<SoundFontDescriptor>& getCatalog() const noexcept { return catalog; }
    [[nodiscard]] SoundFontDescriptor getActiveSoundFont() const;
    [[nodiscard]] juce::String getActiveSoundFontId() const noexcept { return activeId; }

    bool setActiveSoundFontById(const juce::String& id);
    [[nodiscard]] bool fallbackToSafeOfflineBank();

    // Validates RIFF/sfbk header, extracts preset/sample counts, and copies into %LOCALAPPDATA%\OmniTube5\omnitabs\soundfonts\
    // strictly read-only on original file.
    [[nodiscard]] SoundFontImportResult importLocalSoundFont(const juce::File& sourceFile);
    bool removeUserSoundFont(const juce::String& id);

    // Static RIFF/sfbk header validation & inspection helper
    [[nodiscard]] static bool inspectSoundFontHeader(const juce::File& file,
                                                     int& outPresetCount,
                                                     int& outSampleCount,
                                                     juce::String& outError);

private:
    [[nodiscard]] juce::File getUserSoundFontsDir() const;
    [[nodiscard]] juce::File getConfigFile() const;
    void loadConfig();
    bool saveConfig() const;

    AppPaths appPaths;
    juce::File bundledAssetsDir;
    std::vector<SoundFontDescriptor> catalog;
    juce::String activeId;
    juce::String previousValidId;
};

} // namespace omnitube::omnitabs
