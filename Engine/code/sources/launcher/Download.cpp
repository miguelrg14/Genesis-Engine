// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

#include "launcher/Download.hpp"

#include "core/Platform.hpp"
#include "core/Version.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>

#include <cstdio>
#include <cwchar>
#include <memory>
#include <stdexcept>
#include <vector>

#pragma comment (lib, "bcrypt.lib")
#pragma comment (lib, "winhttp.lib")

namespace engine::launcher
{

    Sha256::Sha256 ()
    {
        if (BCryptOpenAlgorithmProvider (&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0
         || BCryptCreateHash (algorithm, &hash, nullptr, 0, nullptr, 0, 0) < 0)
        {
            throw std::runtime_error ("Windows cannot compute SHA-256");
        }
    }

    Sha256::~Sha256 ()
    {
        if (hash)      BCryptDestroyHash (hash);
        if (algorithm) BCryptCloseAlgorithmProvider (algorithm, 0);
    }

    void Sha256::add (std::span< const std::uint8_t > bytes)
    {
        if (BCryptHashData (hash, const_cast< PUCHAR >(bytes.data ()), ULONG(bytes.size ()), 0) < 0) throw std::runtime_error ("Windows cannot compute SHA-256");
    }

    std::string Sha256::finish ()
    {
        std::uint8_t digest[32];

        if (BCryptFinishHash (hash, digest, sizeof(digest), 0) < 0) throw std::runtime_error ("Windows cannot compute SHA-256");

        std::string text;

        for (const std::uint8_t byte : digest)
        {
            text += "0123456789abcdef"[byte >> 4];
            text += "0123456789abcdef"[byte & 15];
        }

        return text;
    }

    std::string compute_sha256 (std::span< const std::uint8_t > bytes)
    {
        Sha256 sha;
        sha.add (bytes);
        return sha.finish ();
    }

    bool is_allowed_address (std::string_view address)
    {
        return address.starts_with ("https://api.github.com/repositories/1470080817/") || address.starts_with ("https://github.com/");
    }

    namespace
    {

        struct Closer { void operator () (void * handle) const { WinHttpCloseHandle (handle); } };

        using Handle = std::unique_ptr< void, Closer >;

        void set (HINTERNET handle, DWORD option, DWORD value) { WinHttpSetOption (handle, option, &value, sizeof(value)); }

        std::int64_t read_number (HINTERNET request, const wchar_t * header, std::int64_t otherwise)
        {
            wchar_t text[32] {};
            DWORD   size = sizeof(text) - sizeof(wchar_t);

            if (!WinHttpQueryHeaders (request, WINHTTP_QUERY_CUSTOM, header, text, &size, WINHTTP_NO_HEADER_INDEX)) return otherwise;

            return std::wcstoll (text, nullptr, 10);
        }

    }

    Download_Result download (const std::string & address, const std::function< bool (std::span< const std::uint8_t >) > & sink,
                              std::uint64_t most_bytes, std::stop_token stop)
    {
        using Status = Download_Result::Status;

        Download_Result result;

        if (!is_allowed_address (address)) return result;

        const std::wstring wide = platform::from_utf8 (address).wstring ();

        URL_COMPONENTS parts {};
        parts.dwStructSize     = sizeof(parts);
        parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = DWORD(-1);

        if (!WinHttpCrackUrl (wide.c_str (), 0, 0, &parts) || parts.nScheme != INTERNET_SCHEME_HTTPS) return result;

        const std::wstring host (parts.lpszHostName, parts.dwHostNameLength);
        const std::wstring rest (parts.lpszUrlPath, parts.dwUrlPathLength + parts.dwExtraInfoLength);

        const std::wstring agent = L"Genesis-Launcher/" + platform::from_utf8 (get_engine_version ().to_text ()).wstring ();

        const Handle session (WinHttpOpen (agent.c_str (), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
        if (!session) return result;

        // Cancel is looked at between reads: no handle is closed from another thread.
        WinHttpSetTimeouts (session.get (), 10000, 10000, 10000, 10000);

        const Handle connection (WinHttpConnect (session.get (), host.c_str (), parts.nPort, 0));
        if (!connection) return result;

        const Handle request (WinHttpOpenRequest (connection.get (), L"GET", rest.c_str (), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
        if (!request) return result;

        // Nothing of the user goes out: no cookies and no login. A redirect stays in HTTPS.
        set (request.get (), WINHTTP_OPTION_DISABLE_FEATURE,  WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION);
        set (request.get (), WINHTTP_OPTION_REDIRECT_POLICY,  WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP);

        if (stop.stop_requested ()) { result.status = Status::cancelled; return result; }

        if (!WinHttpSendRequest (request.get (), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse (request.get (), nullptr)) return result;

        DWORD status = 0, size = sizeof(status);

        WinHttpQueryHeaders (request.get (), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);

        result.http = int(status);

        if ((status == 403 || status == 429) && read_number (request.get (), L"x-ratelimit-remaining", 1) == 0)
        {
            result.status = Status::waits;
            result.until  = read_number (request.get (), L"x-ratelimit-reset", 0);
            return result;
        }

        if (status != 200) return result;

        std::vector< std::uint8_t > buffer (64 * 1024);
        std::uint64_t               total = 0;

        for (;;)
        {
            DWORD got = 0;

            if (stop.stop_requested ()) { result.status = Status::cancelled; return result; }

            if (!WinHttpReadData (request.get (), buffer.data (), DWORD(buffer.size ()), &got)) return result;

            if (got == 0) break;

            if ((total += got) > most_bytes || !sink (std::span(buffer).first (got))) return result;
        }

        result.status = Status::done;
        return result;
    }

}
