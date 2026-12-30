/*
===========================================================================
Copyright (C) 2026 the OpenMoHAA team

This file is part of OpenMoHAA source code.

OpenMoHAA source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

OpenMoHAA source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with OpenMoHAA source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
// DESCRIPTION:
// Requests to the account service with the library of Windows, that brings its own certificates.
// Nothing of the engine is included here, its names collide with the ones of Windows.

#include "cl_https.h"

#include <atomic>
#include <memory>
#include <thread>

#define HTTPS_MAX_REPLY (128 * 1024)

struct httpsJob_t {
    std::string       origin, path, token, body;
    httpsReply_t      reply;
    std::atomic<bool> done;
};

// The thread keeps its own reference, so it can be forgotten at any time
static std::shared_ptr<httpsJob_t> httpsJob;

static void Https_Perform(httpsJob_t& job);

bool Https_ValidOrigin(const std::string& origin)
{
    static const char *const starts[] = {"https://", "http://127.0.0.1:", "http://localhost:"};

    for (size_t i = 0; i < 3; i++) {
        const std::string start = starts[i];

        if (origin.compare(0, start.size(), start) == 0) {
            const std::string rest = origin.substr(start.size());

            return !rest.empty()
                && rest.find_first_not_of(i ? "0123456789" : "abcdefghijklmnopqrstuvwxyz0123456789.-:") == std::string::npos;
        }
    }
    return false;
}

bool Https_Start(const std::string& origin, const char *path, const std::string& token, const std::string& body)
{
    if (httpsJob || !Https_ValidOrigin(origin)) {
        return false;
    }

    httpsJob               = std::make_shared<httpsJob_t>();
    httpsJob->origin       = origin;
    httpsJob->path         = path;
    httpsJob->token        = token;
    httpsJob->body         = body;
    httpsJob->reply.status = 0;
    httpsJob->done         = false;

    try {
        std::shared_ptr<httpsJob_t> job = httpsJob;

        std::thread([job]() {
            Https_Perform(*job);
            job->done = true;
        }).detach();
    } catch (...) {
        httpsJob.reset();
        return false;
    }
    return true;
}

bool Https_Busy(void)
{
    return httpsJob != nullptr;
}

bool Https_Take(httpsReply_t& reply)
{
    if (!httpsJob || !httpsJob->done) {
        return false;
    }
    reply = std::move(httpsJob->reply);
    httpsJob.reset();
    return true;
}

void Https_Cancel(void)
{
    httpsJob.reset();
}

#ifdef _WIN32

#    define WIN32_LEAN_AND_MEAN
#    include <windows.h>
#    include <winhttp.h>
#    include <dpapi.h>

#    ifdef _MSC_VER
#        pragma comment(lib, "winhttp.lib")
#        pragma comment(lib, "crypt32.lib")
#    endif

struct httpsHandle_t {
    HINTERNET h;

    explicit httpsHandle_t(HINTERNET handle)
        : h(handle)
    {}

    ~httpsHandle_t()
    {
        if (h) {
            WinHttpCloseHandle(h);
        }
    }

    httpsHandle_t(const httpsHandle_t&)            = delete;
    httpsHandle_t& operator=(const httpsHandle_t&) = delete;
};

// Everything sent in a line is plain ASCII
static std::wstring Https_Wide(const std::string& text)
{
    return std::wstring(text.begin(), text.end());
}

static void Https_Perform(httpsJob_t& job)
{
    const bool        secure = job.origin.compare(0, 8, "https://") == 0;
    const std::string place  = job.origin.substr(secure ? 8 : 7);
    const size_t      colon  = place.find(':');
    const int         port   = colon == std::string::npos ? 443 : atoi(place.c_str() + colon + 1);
    std::wstring      headers = L"Accept: application/json, image/jpeg\r\n";
    DWORD             status = 0, size = sizeof(status), protocols;
    DWORD             disabled = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
    std::string       body;

    if (port <= 0 || port > 65535) {
        return;
    }

    httpsHandle_t session(WinHttpOpen(
        L"MOHAA community client",
        secure ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    ));
    if (!session.h) {
        return;
    }
    WinHttpSetTimeouts(session.h, 5000, 5000, 8000, 8000);
    protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
    WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));

    httpsHandle_t connection(WinHttpConnect(session.h, Https_Wide(place.substr(0, colon)).c_str(), (INTERNET_PORT)port, 0));
    if (!connection.h) {
        return;
    }
    httpsHandle_t request(WinHttpOpenRequest(
        connection.h,
        job.body.empty() ? L"GET" : L"POST",
        Https_Wide(job.path).c_str(),
        NULL,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        secure ? WINHTTP_FLAG_SECURE : 0
    ));
    // The token must never follow the answer of a server to another place
    if (!request.h || !WinHttpSetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled))) {
        return;
    }

    if (!job.body.empty()) {
        headers += L"Content-Type: application/json\r\n";
    }
    if (!job.token.empty()) {
        headers += L"Authorization: Bearer " + Https_Wide(job.token) + L"\r\n";
    }
    if (!WinHttpSendRequest(
            request.h,
            headers.c_str(),
            (DWORD)-1,
            job.body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)job.body.data(),
            (DWORD)job.body.size(),
            (DWORD)job.body.size(),
            0
        )
        || !WinHttpReceiveResponse(request.h, NULL)
        || !WinHttpQueryHeaders(
            request.h,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &status,
            &size,
            WINHTTP_NO_HEADER_INDEX
        )) {
        return;
    }

    for (;;) {
        char  part[8192];
        DWORD got = 0;

        if (!WinHttpReadData(request.h, part, sizeof(part), &got) || body.size() + got > HTTPS_MAX_REPLY) {
            return;
        }
        if (!got) {
            break;
        }
        body.append(part, got);
    }
    job.reply.body   = std::move(body);
    job.reply.status = (int)status;
}

static std::string Https_Crypt(const std::string& in, bool protect)
{
    DATA_BLOB   source = {(DWORD)in.size(), (BYTE *)in.data()};
    DATA_BLOB   result = {0, NULL};
    std::string out;

    if (protect ? CryptProtectData(&source, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &result)
                : CryptUnprotectData(&source, NULL, NULL, NULL, NULL, CRYPTPROTECT_UI_FORBIDDEN, &result)) {
        out.assign((const char *)result.pbData, result.cbData);
        SecureZeroMemory(result.pbData, result.cbData);
        LocalFree(result.pbData);
    }
    return out;
}

std::string Https_Protect(const std::string& text)
{
    return Https_Crypt(text, true);
}

std::string Https_Unprotect(const std::string& data)
{
    return Https_Crypt(data, false);
}

#else

// Not written yet for the other systems, the account stays disconnected
static void Https_Perform(httpsJob_t& job)
{
    (void)job;
}

std::string Https_Protect(const std::string& text)
{
    (void)text;
    return std::string();
}

std::string Https_Unprotect(const std::string& data)
{
    (void)data;
    return std::string();
}

#endif
