#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace omnitube::omnitabs
{

struct SongsterrHttpRequest
{
    static constexpr size_t kDefaultMaxResponseBytes = 16 * 1024 * 1024; // 16 MB

    std::string url;
    std::map<std::string, std::string> headers;
    int connectTimeoutMs = 10000;
    int receiveTimeoutMs = 20000;
    size_t maxResponseBytes = kDefaultMaxResponseBytes;
};

struct SongsterrHttpResponse
{
    int statusCode = 0;
    std::string body;
    std::string error;
    int64_t durationMs = 0;

    [[nodiscard]] bool ok() const noexcept
    {
        return error.empty() && statusCode >= 200 && statusCode < 300;
    }
};

class ISongsterrHttpClient
{
public:
    virtual ~ISongsterrHttpClient() = default;
    [[nodiscard]] virtual SongsterrHttpResponse get(const SongsterrHttpRequest& request,
                                                    const std::atomic<bool>* cancelFlag = nullptr) = 0;
};

class WinHttpSongsterrClient final : public ISongsterrHttpClient
{
public:
    WinHttpSongsterrClient();
    ~WinHttpSongsterrClient() override;

    WinHttpSongsterrClient(const WinHttpSongsterrClient&) = delete;
    WinHttpSongsterrClient& operator=(const WinHttpSongsterrClient&) = delete;

    // Enforces HTTPS-only and strict Songsterr / CloudFront host allowlist.
    [[nodiscard]] static bool isAllowedSongsterrUrl(const std::string& url);

    [[nodiscard]] SongsterrHttpResponse get(const SongsterrHttpRequest& request,
                                            const std::atomic<bool>* cancelFlag = nullptr) override;

private:
    void* sessionHandle = nullptr;
};

} // namespace omnitube::omnitabs
