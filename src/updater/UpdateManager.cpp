#include "updater/UpdateManager.h"
#include "core/RecoveryJournal.h"

#if JUCE_WINDOWS
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <bcrypt.h>
 #include <wincred.h>
#endif

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

namespace omnitube::updater
{
namespace
{
constexpr wchar_t kCredentialTargetName[] = L"OmniTube5/UpdateReadOnlyToken";
constexpr std::int64_t kDiskSpaceSafetyMarginBytes = 32LL * 1024LL * 1024LL; // 32 MiB

juce::String bytesToLowerHex(const std::uint8_t* data, size_t len)
{
    static constexpr char kHex[] = "0123456789abcdef";
    juce::String out;
    out.preallocateBytes(len * 2 + 1);
    for (size_t i = 0; i < len; ++i)
    {
        out << kHex[(data[i] >> 4) & 0x0F] << kHex[data[i] & 0x0F];
    }
    return out;
}

bool parseStrictNonNegativeInt(const juce::String& token, int& outValue)
{
    if (token.isEmpty())
        return false;
    for (int i = 0; i < token.length(); ++i)
    {
        const auto ch = token[i];
        if (ch < '0' || ch > '9')
            return false;
    }
    outValue = token.getIntValue();
    return outValue >= 0;
}

int comparePrereleaseIdentifiers(const juce::String& a, const juce::String& b)
{
    if (a == b)
        return 0;
    if (a.isEmpty())
        return 1; // Release > prerelease
    if (b.isEmpty())
        return -1;

    juce::StringArray partsA;
    juce::StringArray partsB;
    partsA.addTokens(a, ".", "");
    partsB.addTokens(b, ".", "");

    const int n = std::min(partsA.size(), partsB.size());
    for (int i = 0; i < n; ++i)
    {
        if (partsA[i] == partsB[i])
            continue;

        int numA = 0;
        int numB = 0;
        const bool isNumA = parseStrictNonNegativeInt(partsA[i], numA);
        const bool isNumB = parseStrictNonNegativeInt(partsB[i], numB);

        if (isNumA && isNumB)
            return numA < numB ? -1 : 1;
        if (isNumA != isNumB)
            return isNumA ? -1 : 1;
        return partsA[i].compare(partsB[i]) < 0 ? -1 : 1;
    }

    if (partsA.size() != partsB.size())
        return partsA.size() < partsB.size() ? -1 : 1;
    return 0;
}

#if JUCE_WINDOWS
bool computeSha256Bytes(const void* data, size_t numBytes, std::array<std::uint8_t, 32>& outHash, juce::String& outError)
{
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        outError = "No se pudo inicializar BCrypt SHA-256.";
        return false;
    }

    DWORD hashObjSize = 0;
    DWORD cbData = 0;
    status = BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&hashObjSize), sizeof(DWORD), &cbData, 0);
    if (!BCRYPT_SUCCESS(status) || hashObjSize == 0)
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        outError = "No se pudo consultar el tamano de objeto SHA-256.";
        return false;
    }

    std::vector<std::uint8_t> hashObj(hashObjSize);
    status = BCryptCreateHash(hAlg, &hHash, hashObj.data(), hashObjSize, nullptr, 0, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        outError = "No se pudo crear el hash SHA-256.";
        return false;
    }

    if (numBytes > 0)
    {
        status = BCryptHashData(hHash,
                                reinterpret_cast<PUCHAR>(const_cast<void*>(data)),
                                static_cast<ULONG>(numBytes),
                                0);
        if (!BCRYPT_SUCCESS(status))
        {
            BCryptDestroyHash(hHash);
            BCryptCloseAlgorithmProvider(hAlg, 0);
            outError = "Error al calcular SHA-256.";
            return false;
        }
    }

    status = BCryptFinishHash(hHash, outHash.data(), static_cast<ULONG>(outHash.size()), 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        outError = "Error al finalizar SHA-256.";
        return false;
    }
    return true;
}
#endif

bool copyDirectoryContentsShallow(const juce::File& srcDir, const juce::File& dstDir)
{
    if (!dstDir.isDirectory() && !dstDir.createDirectory())
        return false;

    const auto children = srcDir.findChildFiles(juce::File::findFiles, false);
    for (const auto& f : children)
    {
        if (!f.copyFileTo(dstDir.getChildFile(f.getFileName())))
            return false;
    }
    return true;
}

bool isSafeRelativeZipEntry(const juce::String& entryName)
{
    if (entryName.isEmpty())
        return false;
    if (entryName.startsWithChar('/') || entryName.startsWithChar('\\'))
        return false;
    if (entryName.containsChar(':'))
        return false;

    juce::String normalized = entryName.replaceCharacter('\\', '/');
    juce::StringArray segments;
    segments.addTokens(normalized, "/", "");
    for (const auto& seg : segments)
    {
        if (seg == "..")
            return false;
    }
    return true;
}
} // namespace

juce::String channelToString(UpdateChannel channel)
{
    switch (channel)
    {
        case UpdateChannel::stable:      return "stable";
        case UpdateChannel::beta:        return "beta";
        case UpdateChannel::development: return "development";
    }
    return "stable";
}

UpdateChannel channelFromString(const juce::String& text)
{
    const auto lower = text.trim().toLowerCase();
    if (lower == "beta")
        return UpdateChannel::beta;
    if (lower == "development" || lower == "dev")
        return UpdateChannel::development;
    return UpdateChannel::stable;
}

SemanticVersion SemanticVersion::parse(const juce::String& text)
{
    SemanticVersion v;
    auto trimmed = text.trim();
    if (trimmed.startsWithChar('v') || trimmed.startsWithChar('V'))
        trimmed = trimmed.substring(1);

    // Strip optional build metadata (+...)
    const int plusIdx = trimmed.indexOfChar('+');
    if (plusIdx >= 0)
        trimmed = trimmed.substring(0, plusIdx);

    juce::String corePart = trimmed;
    const int dashIdx = trimmed.indexOfChar('-');
    if (dashIdx >= 0)
    {
        corePart = trimmed.substring(0, dashIdx);
        v.prerelease = trimmed.substring(dashIdx + 1).trim();
        if (v.prerelease.isEmpty())
            return {};
    }

    juce::StringArray nums;
    nums.addTokens(corePart, ".", "");
    if (nums.size() != 3)
        return {};

    if (!parseStrictNonNegativeInt(nums[0], v.major)
        || !parseStrictNonNegativeInt(nums[1], v.minor)
        || !parseStrictNonNegativeInt(nums[2], v.patch))
    {
        return {};
    }

    v.valid = true;
    return v;
}

int SemanticVersion::compare(const SemanticVersion& other) const noexcept
{
    if (major != other.major) return major < other.major ? -1 : 1;
    if (minor != other.minor) return minor < other.minor ? -1 : 1;
    if (patch != other.patch) return patch < other.patch ? -1 : 1;
    return comparePrereleaseIdentifiers(prerelease, other.prerelease);
}

juce::String SemanticVersion::toString() const
{
    if (!valid)
        return {};
    juce::String out;
    out << major << "." << minor << "." << patch;
    if (prerelease.isNotEmpty())
        out << "-" << prerelease;
    return out;
}

juce::String UpdateManifest::canonicalPayload(const UpdateManifest& manifest)
{
    juce::String s;
    s << manifest.version.trim() << "|"
      << channelToString(manifest.channel) << "|"
      << manifest.packageFileName.trim() << "|"
      << juce::String(manifest.packageSizeBytes) << "|"
      << manifest.sha256Hex.trim().toLowerCase() << "|"
      << manifest.minCompatibleVersion.trim();
    return s;
}

bool UpdateManifest::parseJson(const juce::String& jsonText,
                               UpdateManifest& outManifest,
                               juce::String& outError)
{
    juce::var parsed;
    if (juce::JSON::parse(jsonText, parsed).failed() || !parsed.isObject())
    {
        outError = juce::String::fromUTF8("Manifiesto JSON inválido.");
        return false;
    }

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
    {
        outError = juce::String::fromUTF8("Objeto de manifiesto vacío.");
        return false;
    }

    UpdateManifest m;
    m.manifestVersion = static_cast<int>(obj->getProperty("manifestVersion"));
    if (m.manifestVersion != 1)
    {
        outError = juce::String::fromUTF8("Versión de manifiesto no soportada.");
        return false;
    }

    m.version = obj->getProperty("version").toString().trim();
    if (!SemanticVersion::parse(m.version).valid)
    {
        outError = juce::String::fromUTF8("Versión semántica inválida en el manifiesto.");
        return false;
    }

    m.channel = channelFromString(obj->getProperty("channel").toString());
    m.publishedUtc = obj->getProperty("publishedUtc").toString().trim();
    m.releaseNotes = obj->getProperty("releaseNotes").toString();
    const auto minComp = obj->getProperty("minCompatibleVersion").toString().trim();
    m.minCompatibleVersion = minComp.isNotEmpty() ? minComp : juce::String("0.1.0");
    m.packageFileName = obj->getProperty("packageFileName").toString().trim();
    m.packageUrl = obj->getProperty("packageUrl").toString().trim();
    m.packageSizeBytes = static_cast<std::int64_t>(obj->getProperty("packageSizeBytes"));
    m.sha256Hex = obj->getProperty("sha256Hex").toString().trim().toLowerCase();
    m.signatureBase64 = obj->getProperty("signatureBase64").toString().trim();

    if (const auto* prevArr = obj->getProperty("previousVersions").getArray())
    {
        for (const auto& item : *prevArr)
        {
            const auto s = item.toString().trim();
            if (s.isNotEmpty())
                m.previousVersions.add(s);
        }
    }

    if (m.packageFileName.isEmpty() || m.packageSizeBytes <= 0 || m.sha256Hex.length() != 64)
    {
        outError = juce::String::fromUTF8("Faltan campos obligatorios (packageFileName, packageSizeBytes o sha256Hex).");
        return false;
    }

    outManifest = std::move(m);
    return true;
}

juce::String UpdateManifest::toJson(const UpdateManifest& m)
{
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("manifestVersion", m.manifestVersion);
    obj->setProperty("version", m.version);
    obj->setProperty("channel", channelToString(m.channel));
    obj->setProperty("publishedUtc", m.publishedUtc);
    obj->setProperty("releaseNotes", m.releaseNotes);
    obj->setProperty("minCompatibleVersion", m.minCompatibleVersion);
    obj->setProperty("packageFileName", m.packageFileName);
    obj->setProperty("packageUrl", m.packageUrl);
    obj->setProperty("packageSizeBytes", static_cast<juce::int64>(m.packageSizeBytes));
    obj->setProperty("sha256Hex", m.sha256Hex.toLowerCase());
    obj->setProperty("signatureBase64", m.signatureBase64);

    juce::Array<juce::var> prev;
    for (const auto& pv : m.previousVersions)
        prev.add(pv);
    obj->setProperty("previousVersions", prev);

    return juce::JSON::toString(juce::var(obj.release()), false);
}

bool CryptoVerifier::computeFileSha256Hex(const juce::File& file,
                                          juce::String& outHex,
                                          juce::String& outError)
{
    if (!file.existsAsFile())
    {
        outError = "Archivo no encontrado para calcular SHA-256.";
        return false;
    }

    auto stream = file.createInputStream();
    if (stream == nullptr)
    {
        outError = "No se pudo abrir el archivo para lectura SHA-256.";
        return false;
    }

#if JUCE_WINDOWS
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        outError = "Error al abrir BCrypt SHA-256.";
        return false;
    }

    DWORD hashObjSize = 0;
    DWORD cbData = 0;
    status = BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&hashObjSize), sizeof(DWORD), &cbData, 0);
    if (!BCRYPT_SUCCESS(status) || hashObjSize == 0)
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        outError = "Error al consultar longitud de hash SHA-256.";
        return false;
    }

    std::vector<std::uint8_t> hashObj(hashObjSize);
    status = BCryptCreateHash(hAlg, &hHash, hashObj.data(), hashObjSize, nullptr, 0, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        outError = "Error al crear hash SHA-256.";
        return false;
    }

    std::array<std::uint8_t, 65536> buffer {};
    while (!stream->isExhausted())
    {
        const int readBytes = stream->read(buffer.data(), static_cast<int>(buffer.size()));
        if (readBytes < 0)
        {
            BCryptDestroyHash(hHash);
            BCryptCloseAlgorithmProvider(hAlg, 0);
            outError = "Error de lectura al calcular SHA-256.";
            return false;
        }
        if (readBytes > 0)
        {
            status = BCryptHashData(hHash, buffer.data(), static_cast<ULONG>(readBytes), 0);
            if (!BCRYPT_SUCCESS(status))
            {
                BCryptDestroyHash(hHash);
                BCryptCloseAlgorithmProvider(hAlg, 0);
                outError = "Error BCryptHashData.";
                return false;
            }
        }
    }

    std::array<std::uint8_t, 32> digest {};
    status = BCryptFinishHash(hHash, digest.data(), static_cast<ULONG>(digest.size()), 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        outError = "Error BCryptFinishHash.";
        return false;
    }

    outHex = bytesToLowerHex(digest.data(), digest.size());
    return true;
#else
    juce::MemoryBlock data;
    if (!file.loadFileAsData(data))
    {
        outError = "No se pudo leer el archivo.";
        return false;
    }
    outHex = RecoveryJournal::computeSha256Hex(data);
    return true;
#endif
}

bool CryptoVerifier::verifyEcdsaP256Signature(const juce::MemoryBlock& eccPublicBlob72,
                                              const juce::String& messageUtf8,
                                              const juce::String& signatureBase64,
                                              juce::String& outError)
{
#if JUCE_WINDOWS
    if (eccPublicBlob72.getSize() != 72)
    {
        outError = juce::String::fromUTF8("Clave pública ECDSA P-256 no configurada o tamaño inválido (esperado 72 bytes).");
        return false;
    }

    const auto* keyHeader = static_cast<const BCRYPT_ECCKEY_BLOB*>(eccPublicBlob72.getData());
    if (keyHeader->dwMagic != BCRYPT_ECDSA_PUBLIC_P256_MAGIC || keyHeader->cbKey != 32)
    {
        outError = juce::String::fromUTF8("Cabecera de clave pública ECDSA P-256 inválida.");
        return false;
    }

    if (signatureBase64.trim().isEmpty())
    {
        outError = juce::String::fromUTF8("El manifiesto no contiene firma criptográfica.");
        return false;
    }

    juce::MemoryOutputStream decodedSig;
    if (!juce::Base64::convertFromBase64(decodedSig, signatureBase64.trim()) || decodedSig.getDataSize() != 64)
    {
        outError = juce::String::fromUTF8("Firma Base64 inválida (esperados 64 bytes ECDSA P-256).");
        return false;
    }

    const auto utf8 = messageUtf8.toRawUTF8();
    const size_t utf8Len = std::strlen(utf8);
    std::array<std::uint8_t, 32> digest {};
    if (!computeSha256Bytes(utf8, utf8Len, digest, outError))
        return false;

    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_KEY_HANDLE hKey = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        outError = "No se pudo abrir proveedor BCrypt ECDSA P-256.";
        return false;
    }

    status = BCryptImportKeyPair(hAlg,
                                 nullptr,
                                 BCRYPT_ECCPUBLIC_BLOB,
                                 &hKey,
                                 reinterpret_cast<PUCHAR>(const_cast<void*>(eccPublicBlob72.getData())),
                                 static_cast<ULONG>(eccPublicBlob72.getSize()),
                                 0);
    if (!BCRYPT_SUCCESS(status))
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        outError = juce::String::fromUTF8("No se pudo importar la clave pública ECDSA P-256.");
        return false;
    }

    status = BCryptVerifySignature(hKey,
                                   nullptr,
                                   digest.data(),
                                   static_cast<ULONG>(digest.size()),
                                   reinterpret_cast<PUCHAR>(const_cast<void*>(decodedSig.getData())),
                                   static_cast<ULONG>(decodedSig.getDataSize()),
                                   0);

    BCryptDestroyKey(hKey);
    BCryptCloseAlgorithmProvider(hAlg, 0);

    if (!BCRYPT_SUCCESS(status))
    {
        outError = juce::String::fromUTF8("Firma criptográfica ECDSA P-256 inválida o manifiesto alterado.");
        return false;
    }

    return true;
#else
    juce::ignoreUnused(eccPublicBlob72, messageUtf8, signatureBase64);
    outError = "Verificacion CNG disponible solo en Windows.";
    return false;
#endif
}

bool CryptoVerifier::generateEphemeralKeyPairForTest(juce::MemoryBlock& outPublicBlob72,
                                                     juce::MemoryBlock& outPrivateBlob104,
                                                     juce::String& outError)
{
#if JUCE_WINDOWS
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_KEY_HANDLE hKey = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        outError = "Error al abrir BCrypt ECDSA P-256.";
        return false;
    }

    status = BCryptGenerateKeyPair(hAlg, &hKey, 256, 0);
    if (BCRYPT_SUCCESS(status))
        status = BCryptFinalizeKeyPair(hKey, 0);

    if (!BCRYPT_SUCCESS(status))
    {
        if (hKey != nullptr) BCryptDestroyKey(hKey);
        BCryptCloseAlgorithmProvider(hAlg, 0);
        outError = "Error al generar par de claves ECDSA P-256.";
        return false;
    }

    ULONG pubSize = 0;
    ULONG privSize = 0;
    status = BCryptExportKey(hKey, nullptr, BCRYPT_ECCPUBLIC_BLOB, nullptr, 0, &pubSize, 0);
    if (BCRYPT_SUCCESS(status))
        status = BCryptExportKey(hKey, nullptr, BCRYPT_ECCPRIVATE_BLOB, nullptr, 0, &privSize, 0);

    if (!BCRYPT_SUCCESS(status) || pubSize != 72 || privSize != 104)
    {
        BCryptDestroyKey(hKey);
        BCryptCloseAlgorithmProvider(hAlg, 0);
        outError = "Error al consultar tamano de exportacion ECDSA P-256.";
        return false;
    }

    outPublicBlob72.setSize(pubSize, true);
    outPrivateBlob104.setSize(privSize, true);
    status = BCryptExportKey(hKey, nullptr, BCRYPT_ECCPUBLIC_BLOB,
                             static_cast<PUCHAR>(outPublicBlob72.getData()), pubSize, &pubSize, 0);
    if (BCRYPT_SUCCESS(status))
    {
        status = BCryptExportKey(hKey, nullptr, BCRYPT_ECCPRIVATE_BLOB,
                                 static_cast<PUCHAR>(outPrivateBlob104.getData()), privSize, &privSize, 0);
    }

    BCryptDestroyKey(hKey);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        outError = "Error al exportar par de claves ECDSA P-256.";
        return false;
    }
    return true;
#else
    juce::ignoreUnused(outPublicBlob72, outPrivateBlob104);
    outError = "CNG disponible solo en Windows.";
    return false;
#endif
}

bool CryptoVerifier::signEcdsaP256ForTest(const juce::MemoryBlock& eccPrivateBlob104,
                                          const juce::String& messageUtf8,
                                          juce::String& outSignatureBase64,
                                          juce::String& outError)
{
#if JUCE_WINDOWS
    if (eccPrivateBlob104.getSize() != 104)
    {
        outError = "Blob privado ECDSA P-256 invalido.";
        return false;
    }

    const auto utf8 = messageUtf8.toRawUTF8();
    std::array<std::uint8_t, 32> digest {};
    if (!computeSha256Bytes(utf8, std::strlen(utf8), digest, outError))
        return false;

    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_KEY_HANDLE hKey = nullptr;
    NTSTATUS status = BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0);
    if (!BCRYPT_SUCCESS(status))
    {
        outError = "Error al abrir BCrypt ECDSA P-256.";
        return false;
    }

    status = BCryptImportKeyPair(hAlg,
                                 nullptr,
                                 BCRYPT_ECCPRIVATE_BLOB,
                                 &hKey,
                                 reinterpret_cast<PUCHAR>(const_cast<void*>(eccPrivateBlob104.getData())),
                                 static_cast<ULONG>(eccPrivateBlob104.getSize()),
                                 0);
    if (!BCRYPT_SUCCESS(status))
    {
        BCryptCloseAlgorithmProvider(hAlg, 0);
        outError = "Error al importar clave privada ECDSA P-256.";
        return false;
    }

    ULONG sigSize = 0;
    status = BCryptSignHash(hKey, nullptr, digest.data(), static_cast<ULONG>(digest.size()),
                            nullptr, 0, &sigSize, 0);
    std::vector<std::uint8_t> sig(sigSize);
    if (BCRYPT_SUCCESS(status) && sigSize == 64)
    {
        status = BCryptSignHash(hKey, nullptr, digest.data(), static_cast<ULONG>(digest.size()),
                                sig.data(), sigSize, &sigSize, 0);
    }

    BCryptDestroyKey(hKey);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    if (!BCRYPT_SUCCESS(status) || sigSize != 64)
    {
        outError = "Error al firmar hash con ECDSA P-256.";
        return false;
    }

    outSignatureBase64 = juce::Base64::toBase64(sig.data(), sig.size());
    return true;
#else
    juce::ignoreUnused(eccPrivateBlob104, messageUtf8, outSignatureBase64);
    outError = "CNG disponible solo en Windows.";
    return false;
#endif
}

bool CryptoVerifier::parseHexPublicKeyBlob(const juce::String& hexText, juce::MemoryBlock& outBlob72)
{
    const auto clean = hexText.trim().removeCharacters(" \r\n\t");
    if (clean.length() != 144)
        return false;

    outBlob72.setSize(72, true);
    auto* bytes = static_cast<std::uint8_t*>(outBlob72.getData());
    for (int i = 0; i < 72; ++i)
    {
        const auto pair = clean.substring(i * 2, i * 2 + 2);
        const int v = pair.getHexValue32();
        if (v < 0 || v > 255)
            return false;
        bytes[i] = static_cast<std::uint8_t>(v);
    }
    return true;
}

juce::MemoryBlock CryptoVerifier::getAnchoredReleasePublicKey()
{
    // Intentionally empty until the owner generates an offline signing key via scripts/sign-manifest.ps1
    // and pins its public 72-byte EccPublicBlob before publishing a formal Release (§27.6, §31).
    return {};
}

bool CredentialStore::saveReadOnlyToken(const juce::String& token, juce::String& outError)
{
#if JUCE_WINDOWS
    const auto trimmed = token.trim();
    if (trimmed.isEmpty())
    {
        outError = "El token no puede estar vacio.";
        return false;
    }

    const auto utf8 = trimmed.toStdString();
    CREDENTIALW cred {};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(kCredentialTargetName);
    cred.CredentialBlobSize = static_cast<DWORD>(utf8.size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(utf8.data()));
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    cred.UserName = const_cast<LPWSTR>(L"OmniTube5UpdateReader");

    if (!CredWriteW(&cred, 0))
    {
        outError = "No se pudo guardar la credencial en Windows Credential Manager.";
        return false;
    }
    return true;
#else
    juce::ignoreUnused(token);
    outError = "Windows Credential Manager solo disponible en Windows.";
    return false;
#endif
}

bool CredentialStore::hasReadOnlyToken()
{
#if JUCE_WINDOWS
    PCREDENTIALW pCred = nullptr;
    if (!CredReadW(kCredentialTargetName, CRED_TYPE_GENERIC, 0, &pCred) || pCred == nullptr)
        return false;
    const bool ok = (pCred->CredentialBlobSize > 0);
    if (pCred->CredentialBlob != nullptr && pCred->CredentialBlobSize > 0)
        SecureZeroMemory(pCred->CredentialBlob, pCred->CredentialBlobSize);
    CredFree(pCred);
    return ok;
#else
    return false;
#endif
}

juce::String CredentialStore::loadReadOnlyToken()
{
#if JUCE_WINDOWS
    PCREDENTIALW pCred = nullptr;
    if (!CredReadW(kCredentialTargetName, CRED_TYPE_GENERIC, 0, &pCred) || pCred == nullptr)
        return {};

    juce::String result;
    if (pCred->CredentialBlob != nullptr && pCred->CredentialBlobSize > 0)
    {
        result = juce::String::fromUTF8(reinterpret_cast<const char*>(pCred->CredentialBlob),
                                        static_cast<int>(pCred->CredentialBlobSize));
        SecureZeroMemory(pCred->CredentialBlob, pCred->CredentialBlobSize);
    }
    CredFree(pCred);
    return result;
#else
    return {};
#endif
}

bool CredentialStore::deleteReadOnlyToken()
{
#if JUCE_WINDOWS
    return CredDeleteW(kCredentialTargetName, CRED_TYPE_GENERIC, 0) != FALSE;
#else
    return false;
#endif
}

UpdateSafetyGuard::GuardDecision UpdateSafetyGuard::evaluate(const ActivitySnapshot& activity)
{
    if (activity.isRecording)
        return { false, juce::String::fromUTF8("Bloqueado: hay una grabación activa. Detén la grabación o usa 'Instalar al cerrar'.") };
    if (activity.isLooperWriting)
        return { false, juce::String::fromUTF8("Bloqueado: el Looper está grabando o en Overdub.") };
    if (activity.isSavingScene)
        return { false, juce::String::fromUTF8("Bloqueado: se está guardando una escena en disco.") };
    if (activity.isExporting)
        return { false, juce::String::fromUTF8("Bloqueado: hay una exportación o reamping en curso.") };
    if (activity.isAudioActiveUnmuted)
        return { false, juce::String::fromUTF8("Bloqueado: el motor de audio está activo sin MUTE. Activa MUTE o usa 'Instalar al cerrar'.") };

    return { true, {} };
}

UpdateManager::UpdateManager(const AppPaths& paths, const juce::MemoryBlock& publicKeyOverride)
    : appPaths(paths),
      pinnedPublicKey(publicKeyOverride.getSize() > 0 ? publicKeyOverride : CryptoVerifier::getAnchoredReleasePublicKey())
{
}

bool UpdateManager::isAllowedRemoteUrl(const juce::String& url)
{
    const auto trimmed = url.trim();
    if (trimmed.isEmpty() || trimmed.containsAnyOf(" \t\r\n"))
        return false;
    return trimmed.startsWithIgnoreCase("https://") && trimmed.length() > 10;
}

bool UpdateManager::isChannelEligible(UpdateChannel selectedChannel, UpdateChannel manifestChannel) noexcept
{
    switch (selectedChannel)
    {
        case UpdateChannel::stable:      return manifestChannel == UpdateChannel::stable;
        case UpdateChannel::beta:        return manifestChannel == UpdateChannel::stable || manifestChannel == UpdateChannel::beta;
        case UpdateChannel::development: return true;
    }
    return false;
}

bool UpdateManager::isVersionUpgradeAllowed(const juce::String& currentVersion,
                                            const juce::String& candidateVersion,
                                            UpdateChannel selectedChannel,
                                            UpdateChannel manifestChannel,
                                            bool allowRollback,
                                            juce::String* outReason)
{
    if (!isChannelEligible(selectedChannel, manifestChannel))
    {
        if (outReason != nullptr)
            *outReason = juce::String::fromUTF8("El canal del paquete no es compatible con el canal seleccionado.");
        return false;
    }

    const auto cur = SemanticVersion::parse(currentVersion);
    const auto cand = SemanticVersion::parse(candidateVersion);
    if (!cur.valid || !cand.valid)
    {
        if (outReason != nullptr)
            *outReason = juce::String::fromUTF8("Formato de versión semántica inválido.");
        return false;
    }

    const int cmp = cand.compare(cur);
    if (cmp <= 0 && !allowRollback)
    {
        if (outReason != nullptr)
            *outReason = juce::String::fromUTF8("Retroceso o misma versión bloqueado (se requiere versión superior o rollback explícito).");
        return false;
    }

    return true;
}

UpdateManager::VerificationResult UpdateManager::verifyLocalPackageAndManifest(
    const juce::File& manifestFile,
    const juce::File& packageZipFile,
    const juce::String& installedVersion,
    UpdateChannel selectedChannel,
    bool allowRollback) const
{
    VerificationResult res;
    if (!manifestFile.existsAsFile())
    {
        res.error = "Archivo de manifiesto no encontrado.";
        return res;
    }
    if (!packageZipFile.existsAsFile())
    {
        res.error = "Archivo de paquete ZIP no encontrado.";
        return res;
    }

    UpdateManifest manifest;
    if (!UpdateManifest::parseJson(manifestFile.loadFileAsString(), manifest, res.error))
        return res;

    if (!isVersionUpgradeAllowed(installedVersion, manifest.version, selectedChannel, manifest.channel, allowRollback, &res.error))
        return res;
    res.versionAllowed = true;

    // 1. Cryptographic signature verification (never rely on hash alone — §27.6, §31)
    const auto payload = UpdateManifest::canonicalPayload(manifest);
    if (!CryptoVerifier::verifyEcdsaP256Signature(pinnedPublicKey, payload, manifest.signatureBase64, res.error))
        return res;
    res.signatureValid = true;

    // 2. Disk space verification
    const std::int64_t requiredBytes = manifest.packageSizeBytes * 3 + kDiskSpaceSafetyMarginBytes;
    const auto freeBytes = appPaths.getUserDataRoot().getBytesFreeOnVolume();
    if (freeBytes > 0 && freeBytes < requiredBytes)
    {
        res.error = juce::String::fromUTF8("Espacio en disco insuficiente para aplicar la actualización con respaldo.");
        return res;
    }
    res.diskSpaceValid = true;

    // 3. Exact byte size check
    if (packageZipFile.getSize() != manifest.packageSizeBytes)
    {
        res.error = juce::String::fromUTF8("Tamaño del paquete corrupto o truncado respecto al manifiesto firmado.");
        return res;
    }
    res.sizeValid = true;

    // 4. Streaming SHA-256 verification
    juce::String actualHash;
    if (!CryptoVerifier::computeFileSha256Hex(packageZipFile, actualHash, res.error))
        return res;

    if (actualHash != manifest.sha256Hex.toLowerCase())
    {
        res.error = juce::String::fromUTF8("Hash SHA-256 no coincide: paquete alterado o corrupto.");
        return res;
    }
    res.hashValid = true;
    res.ok = true;
    res.summary = juce::String::fromUTF8("Verificado: ECDSA P-256 + SHA-256 OK (v") + manifest.version + ")";
    return res;
}

juce::File UpdateManager::getPendingUpdateFile() const
{
    return appPaths.getUpdatesDir().getChildFile("pending_update.json");
}

bool UpdateManager::stageVerifiedUpdateForInstallOnExit(const UpdateManifest& manifest,
                                                        const juce::File& verifiedPackageZip,
                                                        juce::String& outError) const
{
    if (!appPaths.ensureUserDirectoriesExist())
    {
        outError = "No se pudieron crear carpetas de actualizaciones.";
        return false;
    }

    const auto stagedDir = appPaths.getUpdatesDir().getChildFile("staged");
    if (!stagedDir.isDirectory() && !stagedDir.createDirectory())
    {
        outError = "No se pudo crear updates/staged.";
        return false;
    }

    const auto stagedZip = stagedDir.getChildFile(manifest.packageFileName);
    if (!verifiedPackageZip.copyFileTo(stagedZip))
    {
        outError = "No se pudo copiar el paquete verificado a updates/staged.";
        return false;
    }

    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("schemaVersion", 1);
    obj->setProperty("stagedZipPath", stagedZip.getFullPathName());
    obj->setProperty("manifestJson", UpdateManifest::toJson(manifest));
    obj->setProperty("stagedUtc", juce::Time::getCurrentTime().toISO8601(true));

    if (!RecoveryJournal::writeAtomicTextFile(getPendingUpdateFile(), juce::JSON::toString(juce::var(obj.release()), false)))
    {
        outError = "No se pudo escribir pending_update.json.";
        return false;
    }
    return true;
}

bool UpdateManager::hasPendingStagedUpdate(UpdateManifest* outManifest, juce::File* outStagedZip) const
{
    const auto f = getPendingUpdateFile();
    if (!f.existsAsFile())
        return false;

    juce::var parsed;
    if (juce::JSON::parse(f.loadFileAsString(), parsed).failed() || !parsed.isObject())
        return false;

    auto* obj = parsed.getDynamicObject();
    if (obj == nullptr)
        return false;

    const juce::File zip(obj->getProperty("stagedZipPath").toString());
    if (!zip.existsAsFile())
        return false;

    UpdateManifest m;
    juce::String err;
    if (!UpdateManifest::parseJson(obj->getProperty("manifestJson").toString(), m, err))
        return false;

    if (outManifest != nullptr)
        *outManifest = std::move(m);
    if (outStagedZip != nullptr)
        *outStagedZip = zip;
    return true;
}

bool UpdateManager::clearPendingStagedUpdate() const
{
    const auto f = getPendingUpdateFile();
    if (f.existsAsFile())
        return f.deleteFile();
    return true;
}

bool UpdateManager::checkRemoteManifestSync(const juce::String& manifestHttpsUrl,
                                            const juce::String& installedVersion,
                                            UpdateChannel channel,
                                            UpdateManifest& outManifest,
                                            juce::String& outError) const
{
    if (!isAllowedRemoteUrl(manifestHttpsUrl))
    {
        outError = juce::String::fromUTF8("URL rechazada: se requiere HTTPS válido.");
        return false;
    }

    juce::String extraHeaders = "Accept: application/json\r\nUser-Agent: OmniTube5-Updater\r\n";
    const auto token = CredentialStore::loadReadOnlyToken();
    if (token.isNotEmpty())
        extraHeaders << "Authorization: Bearer " << token << "\r\n";

    juce::String body;
    bool fetched = false;
    for (int attempt = 0; attempt < 2 && !fetched; ++attempt)
    {
        auto options = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                           .withExtraHeaders(extraHeaders)
                           .withConnectionTimeoutMs(10000);
        if (auto stream = juce::URL(manifestHttpsUrl).createInputStream(options))
        {
            body = stream->readEntireStreamAsString();
            if (body.isNotEmpty())
                fetched = true;
        }
    }

    if (!fetched)
    {
        outError = juce::String::fromUTF8("Sin conexión o servidor inaccesible (OmniTube 5 sigue operativo sin Internet).");
        return false;
    }

    UpdateManifest parsed;
    if (!UpdateManifest::parseJson(body, parsed, outError))
        return false;

    const auto payload = UpdateManifest::canonicalPayload(parsed);
    if (!CryptoVerifier::verifyEcdsaP256Signature(pinnedPublicKey, payload, parsed.signatureBase64, outError))
        return false;

    if (!isVersionUpgradeAllowed(installedVersion, parsed.version, channel, parsed.channel, false, &outError))
        return false;

    outManifest = std::move(parsed);
    return true;
}

bool UpdateManager::downloadPackageSync(const UpdateManifest& manifest,
                                        const juce::File& destFile,
                                        const std::atomic<bool>& cancelFlag,
                                        std::function<void(double)> progressCallback,
                                        juce::String& outError) const
{
    if (!isAllowedRemoteUrl(manifest.packageUrl))
    {
        outError = juce::String::fromUTF8("URL de paquete rechazada: se requiere HTTPS.");
        return false;
    }

    const std::int64_t requiredBytes = manifest.packageSizeBytes * 3 + kDiskSpaceSafetyMarginBytes;
    const auto freeBytes = destFile.getParentDirectory().getBytesFreeOnVolume();
    if (freeBytes > 0 && freeBytes < requiredBytes)
    {
        outError = juce::String::fromUTF8("Espacio en disco insuficiente para descargar el paquete.");
        return false;
    }

    (void) destFile.getParentDirectory().createDirectory();
    const auto partFile = destFile.getSiblingFile(destFile.getFileName() + ".part");

    juce::String extraHeaders = "Accept: application/octet-stream\r\nUser-Agent: OmniTube5-Updater\r\n";
    const auto token = CredentialStore::loadReadOnlyToken();
    if (token.isNotEmpty())
        extraHeaders << "Authorization: Bearer " << token << "\r\n";

    bool downloaded = false;
    for (int attempt = 0; attempt < 2 && !downloaded && !cancelFlag.load(); ++attempt)
    {
        (void) partFile.deleteFile();
        auto options = juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                           .withExtraHeaders(extraHeaders)
                           .withConnectionTimeoutMs(15000);
        auto inStream = juce::URL(manifest.packageUrl).createInputStream(options);
        if (inStream == nullptr)
            continue;

        auto outStream = partFile.createOutputStream();
        if (outStream == nullptr)
        {
            outError = "No se pudo crear archivo temporal .part.";
            return false;
        }

        std::array<std::uint8_t, 32768> buf {};
        std::int64_t totalRead = 0;
        bool writeOk = true;
        while (!inStream->isExhausted())
        {
            if (cancelFlag.load())
            {
                writeOk = false;
                outError = juce::String::fromUTF8("Descarga cancelada por el usuario.");
                break;
            }

            const int n = inStream->read(buf.data(), static_cast<int>(buf.size()));
            if (n < 0)
            {
                writeOk = false;
                break;
            }
            if (n > 0)
            {
                if (!outStream->write(buf.data(), static_cast<size_t>(n)))
                {
                    writeOk = false;
                    break;
                }
                totalRead += n;
                if (progressCallback && manifest.packageSizeBytes > 0)
                {
                    const double frac = std::clamp(static_cast<double>(totalRead) / static_cast<double>(manifest.packageSizeBytes), 0.0, 1.0);
                    progressCallback(frac);
                }
            }
        }
        outStream->flush();
        outStream.reset();

        if (writeOk && totalRead == manifest.packageSizeBytes)
            downloaded = true;
    }

    if (!downloaded)
    {
        (void) partFile.deleteFile();
        if (outError.isEmpty())
            outError = juce::String::fromUTF8("Descarga incompleta o interrumpida.");
        return false;
    }

    juce::String actualHash;
    if (!CryptoVerifier::computeFileSha256Hex(partFile, actualHash, outError)
        || actualHash != manifest.sha256Hex.toLowerCase())
    {
        (void) partFile.deleteFile();
        outError = juce::String::fromUTF8("Paquete descargado corrupto (SHA-256 inválido). Eliminado automáticamente.");
        return false;
    }

    if (!partFile.moveFileTo(destFile))
    {
        (void) partFile.deleteFile();
        outError = "No se pudo mover el paquete verificado a su destino final.";
        return false;
    }

    return true;
}

UpdateManager::ApplyResult UpdateManager::applyPackageToInstallDirWithRollback(
    const juce::File& verifiedZip,
    const juce::File& installDir,
    const juce::File& userDataRoot,
    const juce::String& currentVersion,
    bool simulateFailureAfterPartialWrite)
{
    ApplyResult result;

    if (!verifiedZip.existsAsFile())
    {
        result.message = "Paquete ZIP no encontrado.";
        return result;
    }

    // Strict separation: installDir must NEVER overlap userDataRoot (§27.9)
    if (userDataRoot != juce::File()
        && (installDir == userDataRoot || installDir.isAChildOf(userDataRoot) || userDataRoot.isAChildOf(installDir)))
    {
        result.message = juce::String::fromUTF8("Seguridad: la carpeta de instalación no puede solaparse con los datos de usuario.");
        return result;
    }

    if (!installDir.isDirectory() && !installDir.createDirectory())
    {
        result.message = "No se pudo crear la carpeta de instalacion.";
        return result;
    }

    // 1. Backup existing binaries to installDir/rollback/<currentVersion>/
    const auto safeVer = currentVersion.retainCharacters("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ._-");
    const auto backupDir = installDir.getChildFile("rollback").getChildFile(safeVer.isNotEmpty() ? safeVer : "previous");
    (void) backupDir.deleteRecursively();
    if (!copyDirectoryContentsShallow(installDir, backupDir))
    {
        result.message = "No se pudo crear copia de rollback antes de actualizar.";
        return result;
    }
    result.backupDir = backupDir;

    // 2. Validate ZIP entries against path traversal
    juce::ZipFile zip(verifiedZip);
    if (zip.getNumEntries() <= 0)
    {
        result.message = "Archivo ZIP vacio o corrupto.";
        return result;
    }

    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        const auto* entry = zip.getEntry(i);
        if (entry == nullptr || !isSafeRelativeZipEntry(entry->filename))
        {
            result.message = juce::String::fromUTF8("Entrada ZIP insegura detectada (path traversal bloqueado).");
            return result;
        }
    }

    // 3. Extract entries
    bool extractOk = true;
    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        if (zip.uncompressEntry(i, installDir, true).failed())
        {
            extractOk = false;
            break;
        }
        if (simulateFailureAfterPartialWrite)
        {
            extractOk = false;
            break;
        }
    }

    // 4. Automatic rollback on partial/failed installation (§27.10, §27.14)
    if (!extractOk)
    {
        const bool restored = copyDirectoryContentsShallow(backupDir, installDir);
        result.ok = false;
        result.rolledBack = restored;
        result.message = restored
            ? juce::String::fromUTF8("Actualización interrumpida: rollback automático completado a v") + currentVersion
            : juce::String::fromUTF8("Error crítico: falló la extracción y no se pudo completar el rollback.");
        return result;
    }

    result.ok = true;
    result.rolledBack = false;
    result.message = juce::String::fromUTF8("Actualización aplicada correctamente (respaldo de rollback conservado).");
    return result;
}

juce::StringArray UpdateManager::listAvailableRollbackVersions(const juce::File& installDir)
{
    juce::StringArray versions;
    const auto rbRoot = installDir.getChildFile("rollback");
    if (!rbRoot.isDirectory())
        return versions;

    for (const auto& dir : rbRoot.findChildFiles(juce::File::findDirectories, false))
        versions.add(dir.getFileName());
    versions.sort(true);
    return versions;
}

bool UpdateManager::restoreRollbackVersion(const juce::File& installDir,
                                           const juce::String& rollbackVersion,
                                           juce::String& outError)
{
    const auto rbDir = installDir.getChildFile("rollback").getChildFile(rollbackVersion);
    if (!rbDir.isDirectory())
    {
        outError = juce::String::fromUTF8("Versión de rollback no encontrada: ") + rollbackVersion;
        return false;
    }

    if (!copyDirectoryContentsShallow(rbDir, installDir))
    {
        outError = "No se pudieron restaurar los binarios de rollback.";
        return false;
    }
    return true;
}
} // namespace omnitube::updater
