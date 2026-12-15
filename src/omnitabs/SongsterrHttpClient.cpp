#include "omnitabs/SongsterrHttpClient.h"

#ifdef _WIN32
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <winhttp.h>
#endif

#include <algorithm>
#include <cctype>
#include <chrono>

namespace omnitube::omnitabs
{

namespace
{
std::string toLowerAscii(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool isCancelled(const std::atomic<bool>* cancelFlag) noexcept
{
    return cancelFlag != nullptr && cancelFlag->load(std::memory_order_relaxed);
}

#ifdef _WIN32
std::wstring utf8ToWide(const std::string& s)
{
    if (s.empty())
        return {};
    const int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0)
        return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), len);
    return out;
}

std::string winErrorToString(DWORD err)
{
    return "WINHTTP_ERR_" + std::to_string(err);
}
#endif
} // namespace

bool WinHttpSongsterrClient::isAllowedSongsterrUrl(const std::string& url)
{
    constexpr const char* kHttpsPrefix = "https://";
    constexpr size_t kPrefixLen = 8;

    if (url.size() <= kPrefixLen)
        return false;

    const std::string prefix = toLowerAscii(url.substr(0, kPrefixLen));
    if (prefix != kHttpsPrefix)
        return false;

    const size_t authorityEnd = url.find_first_of("/?#", kPrefixLen);
    const std::string authority = (authorityEnd == std::string::npos)
                                      ? url.substr(kPrefixLen)
                                      : url.substr(kPrefixLen, authorityEnd - kPrefixLen);

    // Reject credentials/userinfo or control characters in authority
    if (authority.empty() || authority.find('@') != std::string::npos)
        return false;
    for (unsigned char c : authority)
    {
        if (c <= 0x20 || c == '\\')
            return false;
    }

    std::string host = authority;
    const size_t colonPos = authority.find(':');
    if (colonPos != std::string::npos)
    {
        const std::string portStr = authority.substr(colonPos + 1);
        if (portStr != "443")
            return false;
        host = authority.substr(0, colonPos);
    }

    host = toLowerAscii(std::move(host));
    return host == "www.songsterr.com"
        || host == "dqsljvtekg760.cloudfront.net"
        || host == "d3d3l6a6rcgkaf.cloudfront.net";
}

WinHttpSongsterrClient::WinHttpSongsterrClient()
{
#ifdef _WIN32
    sessionHandle = WinHttpOpen(
        L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36",
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);

    if (sessionHandle != nullptr)
    {
        DWORD decompression = WINHTTP_DECOMPRESSION_FLAG_ALL;
        WinHttpSetOption(static_cast<HINTERNET>(sessionHandle),
                         WINHTTP_OPTION_DECOMPRESSION,
                         &decompression,
                         sizeof(decompression));
#if defined(WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL) && defined(WINHTTP_PROTOCOL_FLAG_HTTP2)
        DWORD http2 = WINHTTP_PROTOCOL_FLAG_HTTP2;
        (void) WinHttpSetOption(static_cast<HINTERNET>(sessionHandle),
                                WINHTTP_OPTION_ENABLE_HTTP_PROTOCOL,
                                &http2,
                                sizeof(http2));
#endif
    }
#endif
}

WinHttpSongsterrClient::~WinHttpSongsterrClient()
{
#ifdef _WIN32
    if (sessionHandle != nullptr)
    {
        WinHttpCloseHandle(static_cast<HINTERNET>(sessionHandle));
        sessionHandle = nullptr;
    }
#endif
}

SongsterrHttpResponse WinHttpSongsterrClient::get(const SongsterrHttpRequest& request,
                                                  const std::atomic<bool>* cancelFlag)
{
    SongsterrHttpResponse resp;
    const auto t0 = std::chrono::steady_clock::now();

    auto finishTiming = [&]() {
        const auto t1 = std::chrono::steady_clock::now();
        resp.durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    };

    if (isCancelled(cancelFlag))
    {
        resp.error = "CANCELLED";
        finishTiming();
        return resp;
    }

    if (!isAllowedSongsterrUrl(request.url))
    {
        resp.error = "DISALLOWED_URL";
        finishTiming();
        return resp;
    }

#ifndef _WIN32
    resp.error = "UNSUPPORTED_PLATFORM";
    finishTiming();
    return resp;
#else
    if (sessionHandle == nullptr)
    {
        resp.error = "WINHTTP_NO_SESSION";
        finishTiming();
        return resp;
    }

    const std::wstring wideUrl = utf8ToWide(request.url);
    URL_COMPONENTS urlComp {};
    urlComp.dwStructSize = sizeof(urlComp);
    urlComp.dwSchemeLength = static_cast<DWORD>(-1);
    urlComp.dwHostNameLength = static_cast<DWORD>(-1);
    urlComp.dwUrlPathLength = static_cast<DWORD>(-1);
    urlComp.dwExtraInfoLength = static_cast<DWORD>(-1);

    if (!WinHttpCrackUrl(wideUrl.c_str(), static_cast<DWORD>(wideUrl.size()), 0, &urlComp)
        || urlComp.nScheme != INTERNET_SCHEME_HTTPS)
    {
        resp.error = "INVALID_URL_" + winErrorToString(GetLastError());
        finishTiming();
        return resp;
    }

    const std::wstring host(urlComp.lpszHostName, urlComp.dwHostNameLength);
    std::wstring path;
    if (urlComp.dwUrlPathLength > 0)
        path.assign(urlComp.lpszUrlPath, urlComp.dwUrlPathLength);
    else
        path = L"/";
    if (urlComp.dwExtraInfoLength > 0)
        path.append(urlComp.lpszExtraInfo, urlComp.dwExtraInfoLength);

    if (isCancelled(cancelFlag))
    {
        resp.error = "CANCELLED";
        finishTiming();
        return resp;
    }

    HINTERNET hConnect = WinHttpConnect(static_cast<HINTERNET>(sessionHandle), host.c_str(), urlComp.nPort, 0);
    if (hConnect == nullptr)
    {
        resp.error = "CONNECT_" + winErrorToString(GetLastError());
        finishTiming();
        return resp;
    }

    // Always WINHTTP_FLAG_SECURE (HTTPS verified by OS TLS store)
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"GET",
        path.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);

    if (hRequest == nullptr)
    {
        resp.error = "OPEN_REQ_" + winErrorToString(GetLastError());
        WinHttpCloseHandle(hConnect);
        finishTiming();
        return resp;
    }

    WinHttpSetTimeouts(hRequest,
                       request.connectTimeoutMs,
                       request.connectTimeoutMs,
                       request.receiveTimeoutMs,
                       request.receiveTimeoutMs);

    DWORD decompression = WINHTTP_DECOMPRESSION_FLAG_ALL;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_DECOMPRESSION, &decompression, sizeof(decompression));

    for (const auto& [key, value] : request.headers)
    {
        const std::wstring headerLine = utf8ToWide(key + ": " + value + "\r\n");
        WinHttpAddRequestHeaders(hRequest,
                                 headerLine.c_str(),
                                 static_cast<DWORD>(headerLine.size()),
                                 WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);
    }

    if (isCancelled(cancelFlag))
    {
        resp.error = "CANCELLED";
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        finishTiming();
        return resp;
    }

    BOOL ok = WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (ok)
        ok = WinHttpReceiveResponse(hRequest, nullptr);

    if (!ok)
    {
        resp.error = isCancelled(cancelFlag) ? "CANCELLED" : ("SEND_RECV_" + winErrorToString(GetLastError()));
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        finishTiming();
        return resp;
    }

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (WinHttpQueryHeaders(hRequest,
                            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX,
                            &statusCode,
                            &statusSize,
                            WINHTTP_NO_HEADER_INDEX))
    {
        resp.statusCode = static_cast<int>(statusCode);
    }

    const size_t maxBytes = request.maxResponseBytes > 0
                                ? request.maxResponseBytes
                                : SongsterrHttpRequest::kDefaultMaxResponseBytes;
    std::string body;

    for (;;)
    {
        if (isCancelled(cancelFlag))
        {
            resp.error = "CANCELLED";
            body.clear();
            break;
        }

        DWORD bytesAvailable = 0;
        if (!WinHttpQueryDataAvailable(hRequest, &bytesAvailable))
        {
            resp.error = "QUERY_DATA_" + winErrorToString(GetLastError());
            break;
        }
        if (bytesAvailable == 0)
            break;

        if (body.size() + static_cast<size_t>(bytesAvailable) > maxBytes)
        {
            resp.error = "RESPONSE_TOO_LARGE";
            body.clear();
            break;
        }

        const size_t prevSize = body.size();
        body.resize(prevSize + bytesAvailable);
        DWORD bytesRead = 0;
        if (!WinHttpReadData(hRequest, body.data() + prevSize, bytesAvailable, &bytesRead))
        {
            resp.error = "READ_DATA_" + winErrorToString(GetLastError());
            body.resize(prevSize);
            break;
        }
        body.resize(prevSize + bytesRead);
    }

    resp.body = std::move(body);
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    finishTiming();
    return resp;
#endif
}

} // namespace omnitube::omnitabs
