#pragma once

#include "core/AppPaths.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdint>
#include <functional>

namespace omnitube::updater
{
enum class UpdateChannel
{
    stable,
    beta,
    development
};

[[nodiscard]] juce::String channelToString(UpdateChannel channel);
[[nodiscard]] UpdateChannel channelFromString(const juce::String& text);

struct SemanticVersion
{
    int major = 0;
    int minor = 0;
    int patch = 0;
    juce::String prerelease;
    bool valid = false;

    [[nodiscard]] static SemanticVersion parse(const juce::String& text);
    [[nodiscard]] int compare(const SemanticVersion& other) const noexcept;
    [[nodiscard]] juce::String toString() const;
};

struct UpdateManifest
{
    int manifestVersion = 1;
    juce::String version;
    UpdateChannel channel = UpdateChannel::stable;
    juce::String publishedUtc;
    juce::String releaseNotes;
    juce::String minCompatibleVersion { "0.1.0" };
    juce::String packageFileName;
    juce::String packageUrl;
    std::int64_t packageSizeBytes = 0;
    juce::String sha256Hex;
    juce::String signatureBase64;
    juce::StringArray previousVersions;

    [[nodiscard]] static juce::String canonicalPayload(const UpdateManifest& manifest);
    [[nodiscard]] static bool parseJson(const juce::String& jsonText,
                                        UpdateManifest& outManifest,
                                        juce::String& outError);
    [[nodiscard]] static juce::String toJson(const UpdateManifest& manifest);
};

// Native Windows CNG (bcrypt.dll) ECDSA P-256 + SHA-256 verifier (zero third-party dependencies).
class CryptoVerifier
{
public:
    [[nodiscard]] static bool computeFileSha256Hex(const juce::File& file,
                                                   juce::String& outHex,
                                                   juce::String& outError);

    [[nodiscard]] static bool verifyEcdsaP256Signature(const juce::MemoryBlock& eccPublicBlob72,
                                                       const juce::String& messageUtf8,
                                                       const juce::String& signatureBase64,
                                                       juce::String& outError);

    [[nodiscard]] static bool generateEphemeralKeyPairForTest(juce::MemoryBlock& outPublicBlob72,
                                                              juce::MemoryBlock& outPrivateBlob104,
                                                              juce::String& outError);

    [[nodiscard]] static bool signEcdsaP256ForTest(const juce::MemoryBlock& eccPrivateBlob104,
                                                   const juce::String& messageUtf8,
                                                   juce::String& outSignatureBase64,
                                                   juce::String& outError);

    [[nodiscard]] static bool parseHexPublicKeyBlob(const juce::String& hexText,
                                                    juce::MemoryBlock& outBlob72);

    // Non-secret anchored ECDSA P-256 public key blob (72 bytes, BCRYPT_ECCPUBLIC_BLOB).
    // Production signing private key is NEVER stored in the repository (PROJECT_SPEC.md §27.6, §31).
    [[nodiscard]] static juce::MemoryBlock getAnchoredReleasePublicKey();
};

// Windows Credential Manager wrapper for optional read-only private-repo token (§27.7, §31).
class CredentialStore
{
public:
    [[nodiscard]] static bool saveReadOnlyToken(const juce::String& token, juce::String& outError);
    [[nodiscard]] static bool hasReadOnlyToken();
    [[nodiscard]] static juce::String loadReadOnlyToken();
    [[nodiscard]] static bool deleteReadOnlyToken();
};

// Audio & session safety guard preventing unexpected restarts during recording/playing (§27.8).
class UpdateSafetyGuard
{
public:
    struct ActivitySnapshot
    {
        bool isRecording = false;
        bool isLooperWriting = false;
        bool isAudioActiveUnmuted = false;
        bool isSavingScene = false;
        bool isExporting = false;
    };

    struct GuardDecision
    {
        bool canRestartNow = false;
        juce::String blockReason;
    };

    [[nodiscard]] static GuardDecision evaluate(const ActivitySnapshot& activity);
};

class UpdateManager
{
public:
    struct VerificationResult
    {
        bool ok = false;
        bool signatureValid = false;
        bool hashValid = false;
        bool sizeValid = false;
        bool diskSpaceValid = false;
        bool versionAllowed = false;
        juce::String summary;
        juce::String error;
    };

    struct ApplyResult
    {
        bool ok = false;
        bool rolledBack = false;
        juce::File backupDir;
        juce::String message;
    };

    explicit UpdateManager(const AppPaths& paths,
                           const juce::MemoryBlock& publicKeyOverride = {});

    [[nodiscard]] static bool isAllowedRemoteUrl(const juce::String& url);
    [[nodiscard]] static bool isChannelEligible(UpdateChannel selectedChannel,
                                                UpdateChannel manifestChannel) noexcept;
    [[nodiscard]] static bool isVersionUpgradeAllowed(const juce::String& currentVersion,
                                                      const juce::String& candidateVersion,
                                                      UpdateChannel selectedChannel,
                                                      UpdateChannel manifestChannel,
                                                      bool allowRollback = false,
                                                      juce::String* outReason = nullptr);

    [[nodiscard]] VerificationResult verifyLocalPackageAndManifest(const juce::File& manifestFile,
                                                                   const juce::File& packageZipFile,
                                                                   const juce::String& installedVersion,
                                                                   UpdateChannel selectedChannel,
                                                                   bool allowRollback = false) const;

    [[nodiscard]] bool stageVerifiedUpdateForInstallOnExit(const UpdateManifest& manifest,
                                                           const juce::File& verifiedPackageZip,
                                                           juce::String& outError) const;
    [[nodiscard]] bool hasPendingStagedUpdate(UpdateManifest* outManifest = nullptr,
                                              juce::File* outStagedZip = nullptr) const;
    [[nodiscard]] bool clearPendingStagedUpdate() const;

    [[nodiscard]] bool checkRemoteManifestSync(const juce::String& manifestHttpsUrl,
                                               const juce::String& installedVersion,
                                               UpdateChannel channel,
                                               UpdateManifest& outManifest,
                                               juce::String& outError) const;

    [[nodiscard]] bool downloadPackageSync(const UpdateManifest& manifest,
                                           const juce::File& destFile,
                                           const std::atomic<bool>& cancelFlag,
                                           std::function<void(double)> progressCallback,
                                           juce::String& outError) const;

    // Atomic binary upgrade with automatic rollback on failure; strictly never modifies userDataRoot.
    [[nodiscard]] static ApplyResult applyPackageToInstallDirWithRollback(
        const juce::File& verifiedZip,
        const juce::File& installDir,
        const juce::File& userDataRoot,
        const juce::String& currentVersion,
        bool simulateFailureAfterPartialWrite = false);

    [[nodiscard]] static juce::StringArray listAvailableRollbackVersions(const juce::File& installDir);
    [[nodiscard]] static bool restoreRollbackVersion(const juce::File& installDir,
                                                     const juce::String& rollbackVersion,
                                                     juce::String& outError);

    [[nodiscard]] juce::File getPendingUpdateFile() const;

private:
    AppPaths appPaths;
    juce::MemoryBlock pinnedPublicKey;
};
} // namespace omnitube::updater
