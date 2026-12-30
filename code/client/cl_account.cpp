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
// Account of Overlord in the game: sign in with the browser, own name and picture,
// and the ones of the other signed players of the same server.

#include "client.h"
#include "cl_account.h"
#include "cl_https.h"

#ifdef USE_INTERNAL_SDL_HEADERS
#    include "SDL.h"
#else
#    include <SDL.h>
#endif

#include "../qcommon/json.hpp"
using json = nlohmann::json;

#include <vector>

#define ACCOUNT_FILE     "overlord-cuenta.dat"
#define ACCOUNT_URL      "https://overlordanticheat.cl"
#define ACCOUNT_POLL     3000
#define ACCOUNT_PRESENCE 30000
#define ACCOUNT_ARRIVAL  8000 // the first ones, others may be arriving too
#define ACCOUNT_IDLE     300000 // without a server
#define ACCOUNT_CHANGE   2000   // between two changes of place
#define ACCOUNT_RETRY    15000
#define ACCOUNT_PICTURES 128    // textures of a session

typedef enum {
    REQUEST_NONE,
    REQUEST_CODE,
    REQUEST_POLL,
    REQUEST_PRESENCE,
    REQUEST_PICTURE,
    REQUEST_LEAVE
} accountRequest_t;

struct accountUser_t {
    std::string id, name, avatar;
    std::string nick; // the one of the match, to know that the place is still of the same player
    playerStats_t stats   = {0, 0, PLAYER_NO_AVERAGE, 0};
    qboolean      counted = qfalse; // the service sent them
};

struct accountPicture_t {
    std::string version, jpeg;
    int         retry; // when it can be asked again, 0 if it is here
};

static struct {
    accountState_t                state;
    accountRequest_t              request;
    std::string                   origin;
    std::string                   token;
    std::string                   leaving; // token to end
    std::string                   device, code;
    std::string                   message;
    std::string                   place;    // what the last presence said
    std::string                   asked;    // version of the picture that is coming
    accountUser_t                 user;
    accountUser_t                 players[MAX_CLIENTS];
    std::vector<accountPicture_t> pictures;
    int                           codeEnds;
    int                           nextTime;
    int                           lastPresence;
    int                           arrival; // presences sent from this place
    int                           failures;
} account;

static cvar_t *overlord_url;
static cvar_t *overlord_browser;

cvar_t *Account_PicturesCvar(void)
{
    return Cvar_Get("ui_playerPictures", "1", CVAR_ARCHIVE);
}

// The game writes in Latin-1 and the service in UTF-8
static std::string Account_ToUtf8(const char *text)
{
    std::string out;

    for (; *text; text++) {
        const unsigned char c = *text;

        if (c < 0x80) {
            out += c >= 0x20 && c != 0x7f ? (char)c : ' ';
        } else {
            out += (char)(0xc0 | c >> 6);
            out += (char)(0x80 | (c & 0x3f));
        }
    }
    return out;
}

static std::string Account_FromUtf8(const std::string& text)
{
    std::string out;

    for (size_t i = 0; i < text.size(); i++) {
        const unsigned char c = text[i];

        if (c < 0x80) {
            out += c >= 0x20 && c != 0x7f ? (char)c : ' ';
        } else if ((c == 0xc2 || c == 0xc3) && i + 1 < text.size()) {
            const unsigned char value = (c & 3) << 6 | (text[++i] & 0x3f);

            out += value >= 0xa0 ? (char)value : ' ';
        } else if (c >= 0xc0) {
            out += '?';
        }
    }
    return out;
}

static std::string Account_Field(const json& from, const char *name, size_t limit)
{
    const auto found = from.is_object() ? from.find(name) : from.end();

    if (!from.is_object() || found == from.end() || !found->is_string()) {
        return std::string();
    }
    const std::string& value = found->get_ref<const std::string&>();
    return value.size() <= limit ? value : std::string();
}

static int Account_Number(const json& from, const char *name, int low, int high, int other)
{
    const auto found = from.find(name);

    if (found == from.end() || !found->is_number_integer()) {
        return other;
    }
    return (int)Q_max((int64_t)low, Q_min(found->get<int64_t>(), (int64_t)high));
}

static qboolean Account_Only(const std::string& text, const char *letters)
{
    return (qboolean)(!text.empty() && text.find_first_not_of(letters) == std::string::npos);
}

static accountUser_t Account_ReadUser(const json& from)
{
    accountUser_t user;

    user.id     = Account_FromUtf8(Account_Field(from, "id", 48));
    user.name   = Account_FromUtf8(Account_Field(from, "name", 128));
    user.avatar = Account_Field(from, "avatar", 32);
    user.nick   = Account_FromUtf8(Account_Field(from, "nick", 256));
    // It ends in a path and in the name of a texture
    if (user.avatar.size() != 32 || !Account_Only(user.avatar, "0123456789abcdef")) {
        user.avatar.clear();
    }
    if (from.is_object() && from.contains("stats") && from["stats"].is_object()) {
        const json& stats = from["stats"];

        user.counted          = qtrue;
        user.stats.matches    = Account_Number(stats, "matches", 0, 999999, 0);
        user.stats.winPercent = Account_Number(stats, "winPercent", 0, 100, 0);
        user.stats.average    = Account_Number(stats, "average", -9999, 9999, PLAYER_NO_AVERAGE);
        user.stats.best       = Account_Number(stats, "best", -999, 999, 0);
    }
    return user;
}

static void Account_Save(void)
{
    const std::string data =
        account.token.empty()
            ? std::string()
            : Https_Protect(account.origin + "\n" + account.token + "\n" + account.user.id + "\n" + account.user.name);
    const fileHandle_t file = FS_FOpenFileWrite(ACCOUNT_FILE);

    if (file) {
        // Empty when it was signed out
        if (!data.empty()) {
            FS_Write(data.data(), data.size(), file);
        }
        FS_FCloseFile(file);
    }
}

static void Account_Load(void)
{
    void       *buffer = NULL;
    const long  length = FS_ReadFile(ACCOUNT_FILE, &buffer);
    std::string lines[4];

    if (!buffer) {
        return;
    }
    if (length > 0 && length < 4096) {
        const std::string text = Https_Unprotect(std::string((const char *)buffer, length));
        size_t            start = 0;

        for (int i = 0; i < 4 && start <= text.size(); i++) {
            const size_t end = Q_min(text.find('\n', start), text.size());

            lines[i] = text.substr(start, end - start);
            start    = end + 1;
        }
    }
    FS_FreeFile(buffer);

    // A token is only for the service that gave it
    if (lines[0] == account.origin && !lines[1].empty()) {
        account.token     = lines[1];
        account.user.id   = lines[2];
        account.user.name = lines[3];
        account.state     = ACCOUNT_SIGNED;
    }
}

static void Account_ForgetPlayers(void)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        account.players[i] = accountUser_t();
    }
}

static void Account_Forget(void)
{
    account.state = ACCOUNT_NONE;
    account.token.clear();
    account.device.clear();
    account.code.clear();
    account.place.clear();
    account.user = accountUser_t();
    Account_ForgetPlayers();
}

static void Account_Browse(const std::string& path)
{
    if (overlord_browser->integer) {
        SDL_OpenURL((account.origin + path).c_str());
    } else {
        Com_Printf("Overlord: %s%s\n", account.origin.c_str(), path.c_str());
    }
}

void Account_OpenCodePage(void)
{
    if (account.state == ACCOUNT_WAITING) {
        Account_Browse("/conectar?codigo=" + account.code);
    }
}

void Account_OpenAccountPage(void)
{
    Account_Browse("/dashboard");
}

void Account_Refresh(void)
{
    if (account.state == ACCOUNT_SIGNED) {
        account.nextTime     = 0;
        account.lastPresence = 0;
    }
}

void Account_Connect(void)
{
    if (account.state != ACCOUNT_NONE) {
        return;
    }
    account.message.clear();
    account.state    = ACCOUNT_ASKING;
    account.nextTime = 0;
    account.failures = 0;
}

void Account_Cancel(void)
{
    if (account.state == ACCOUNT_ASKING || account.state == ACCOUNT_WAITING) {
        Account_Forget();
        account.message.clear();
    }
}

void Account_SignOut(void)
{
    if (account.state == ACCOUNT_SIGNED) {
        account.leaving = account.token;
        Account_Forget();
        account.message  = "Cerraste la sesi\xF3n";
        account.nextTime = 0;
        account.failures = 0;
        Account_Save();
    }
}

accountInfo_t Account_Info(void)
{
    accountInfo_t info;

    info.state   = account.state;
    info.name    = account.user.name.c_str();
    info.id      = account.user.id.c_str();
    info.code    = account.code.c_str();
    info.message = account.message.c_str();
    info.stats   = account.user.counted ? &account.user.stats : NULL;
    info.seconds = account.state == ACCOUNT_WAITING ? Q_max(0, (account.codeEnds - Sys_Milliseconds()) / 1000) : 0;
    return info;
}

static const char *Account_Nick(int clientNum)
{
    const int offset = cl.gameState.stringOffsets[CS_PLAYERS + clientNum];

    return offset ? Info_ValueForKey(cl.gameState.stringData + offset, "name") : "";
}

// Server, place and name in the match. False when there is nothing to tell
static qboolean Account_Place(json& place)
{
    const char *nick;

    if (clc.state != CA_ACTIVE || clc.demoplaying || com_sv_running->integer || clc.clientNum < 0
        || clc.clientNum >= MAX_CLIENTS
        || (clc.serverAddress.type != NA_IP && clc.serverAddress.type != NA_IP6)) {
        return qfalse;
    }
    nick = Account_Nick(clc.clientNum);
    if (!*nick) {
        return qfalse;
    }
    place["server"] = NET_AdrToStringwPort(clc.serverAddress);
    place["client"] = clc.clientNum;
    place["name"]   = Account_ToUtf8(nick);
    return qtrue;
}

static accountPicture_t *Account_Picture(const std::string& version)
{
    for (size_t i = 0; i < account.pictures.size(); i++) {
        if (account.pictures[i].version == version) {
            return &account.pictures[i];
        }
    }
    return NULL;
}

static qboolean Account_WantsPicture(const std::string& version, int now)
{
    const accountPicture_t *picture;

    if (version.empty()) {
        return qfalse;
    }
    picture = Account_Picture(version);
    return (qboolean)(picture ? picture->retry && now - picture->retry >= 0 : account.pictures.size() < ACCOUNT_PICTURES);
}

static void Account_Send(accountRequest_t request, const char *path, const std::string& token, const std::string& body)
{
    if (Https_Start(account.origin, path, token, body)) {
        account.request = request;
        return;
    }
    account.nextTime = Sys_Milliseconds() + ACCOUNT_RETRY;
    if (request == REQUEST_CODE) {
        Account_Forget();
        account.message = "No se pudo conectar con Overlord";
    }
}

static void Account_Failed(int now)
{
    account.failures = Q_min(account.failures + 1, 5);
    account.nextTime = now + ACCOUNT_RETRY * account.failures;
}

static void Account_GotCode(const httpsReply_t& reply, const json& body, int now)
{
    account.device = Account_Field(body, "device", 128);
    account.code   = Account_Field(body, "code", 16);
    if (account.state != ACCOUNT_ASKING) {
        return;
    }
    // It ends in the address of a page
    if (reply.status != 200 || account.device.empty() || !Account_Only(account.code, "ABCDEFGHJKLMNPQRSTUVWXYZ23456789-")) {
        Account_Forget();
        account.message = reply.status == 429 ? "Pediste muchos c\xF3" "digos, espera unos minutos"
                                              : "No se pudo conectar con Overlord";
        return;
    }
    account.state    = ACCOUNT_WAITING;
    account.codeEnds = now + 600000;
    account.nextTime = now + ACCOUNT_POLL;
    Account_OpenCodePage();
}

static void Account_GotPoll(const httpsReply_t& reply, const json& body, int now)
{
    const std::string status = Account_Field(body, "status", 16);
    const std::string token  = Account_Field(body, "token", 128);

    if (status == "ok" && !token.empty()) {
        if (account.state != ACCOUNT_WAITING) {
            // cancelled in the meantime
            account.leaving = token;
            return;
        }
        account.state = ACCOUNT_SIGNED;
        account.token = token;
        account.user  = Account_ReadUser(body["account"]);
        account.code.clear();
        account.device.clear();
        account.message.clear();
        account.lastPresence = 0;
        account.nextTime     = 0;
        Account_Save();
    } else if (account.state == ACCOUNT_WAITING) {
        if (status == "expired" || now - account.codeEnds >= 0) {
            Account_Forget();
            account.message = "El c\xF3" "digo venci\xF3, pide otro";
        } else if (reply.status == 200) {
            account.nextTime = now + ACCOUNT_POLL;
        } else {
            Account_Failed(now);
        }
    }
}

static void Account_GotPresence(const httpsReply_t& reply, const json& body, int now)
{
    accountUser_t user;

    if (account.state != ACCOUNT_SIGNED) {
        return;
    }
    if (reply.status == 401) {
        Account_Forget();
        account.message = "La sesi\xF3n termin\xF3, vuelve a conectar tu cuenta";
        Account_Save();
        return;
    }
    if (reply.status != 200 || !body.is_object() || !body.contains("account")) {
        account.place.clear();
        Account_Failed(now);
        return;
    }

    user = Account_ReadUser(body["account"]);
    if (user.name != account.user.name || user.id != account.user.id) {
        account.user = user;
        Account_Save();
    }
    account.user = user;

    Account_ForgetPlayers();
    if (body.contains("players") && body["players"].is_array()) {
        for (const json& item : body["players"]) {
            if (item.is_object() && item.contains("client") && item["client"].is_number_integer()) {
                const int client = item["client"].get<int>();

                if (client >= 0 && client < MAX_CLIENTS) {
                    account.players[client] = Account_ReadUser(item);
                }
            }
        }
    }
}

static void Account_GotPicture(const httpsReply_t& reply, int now)
{
    accountPicture_t *picture = Account_Picture(account.asked);

    if (!picture) {
        account.pictures.push_back(accountPicture_t());
        picture          = &account.pictures.back();
        picture->version = account.asked;
    }
    picture->retry = 0;
    if (reply.status == 200) {
        picture->jpeg = reply.body;
    } else {
        // One that was taken away does not come back
        picture->retry = now + (reply.status == 404 ? 600000 : 60000);
        if (!picture->retry) {
            picture->retry = 1;
        }
    }
}

static void Account_Take(int now)
{
    httpsReply_t           reply;
    const accountRequest_t request = account.request;
    json                   body;

    if (!Https_Take(reply)) {
        return;
    }
    account.request = REQUEST_NONE;
    if (reply.status) {
        account.failures = 0;
    }
    if (request != REQUEST_PICTURE) {
        body = json::parse(reply.body, nullptr, false);
        if (body.is_discarded()) {
            body = json::object();
        }
    }

    try {
        switch (request) {
        case REQUEST_CODE:
            Account_GotCode(reply, body, now);
            break;
        case REQUEST_POLL:
            Account_GotPoll(reply, body, now);
            break;
        case REQUEST_PRESENCE:
            Account_GotPresence(reply, body, now);
            break;
        case REQUEST_PICTURE:
            Account_GotPicture(reply, now);
            break;
        case REQUEST_LEAVE:
            if (reply.status) {
                account.leaving.clear();
            } else {
                Account_Failed(now);
            }
            break;
        default:
            break;
        }
    } catch (const json::exception&) {
        // Something else than what the service sends
        Account_Failed(now);
    }
}

static void Account_AskPicture(int now)
{
    const std::string *wanted = NULL;

    if (Account_WantsPicture(account.user.avatar, now)) {
        wanted = &account.user.avatar;
    }
    for (int i = 0; i < MAX_CLIENTS && !wanted && Account_PicturesCvar()->integer; i++) {
        if (Account_WantsPicture(account.players[i].avatar, now)) {
            wanted = &account.players[i].avatar;
        }
    }
    if (wanted) {
        account.asked = *wanted;
        Account_Send(REQUEST_PICTURE, va("/api/game/avatars/%s", account.asked.c_str()), std::string(), std::string());
    }
}

static void Account_AskPresence(int now)
{
    json              body  = json::object();
    const qboolean    match = Account_Place(body);
    const std::string place = body.dump(-1, ' ', false, json::error_handler_t::replace);
    const int         wait  = place != account.place ? ACCOUNT_CHANGE
                            : !match               ? ACCOUNT_IDLE
                            : account.arrival < 4  ? ACCOUNT_ARRIVAL
                                                   : ACCOUNT_PRESENCE;

    if (place != account.place && !account.place.empty()) {
        // of the match before
        Account_ForgetPlayers();
    }
    if (account.lastPresence && now - account.lastPresence < wait) {
        return;
    }
    account.arrival      = place != account.place ? 1 : account.arrival + 1;
    account.place        = place;
    account.lastPresence = now ? now : 1;
    Account_Send(REQUEST_PRESENCE, "/api/game/presence", account.token, place);
}

void Account_Frame(void)
{
    const int now = Sys_Milliseconds();

    if (Https_Busy()) {
        Account_Take(now);
        return;
    }
    if (account.nextTime && now - account.nextTime < 0) {
        return;
    }

    if (!account.leaving.empty()) {
        Account_Send(REQUEST_LEAVE, "/api/game/logout", account.leaving, "{}");
        return;
    }
    switch (account.state) {
    case ACCOUNT_ASKING:
        Account_Send(REQUEST_CODE, "/api/game/login", std::string(), "{}");
        break;
    case ACCOUNT_WAITING:
        Account_Send(REQUEST_POLL, "/api/game/login/poll", std::string(), json({{"device", account.device}}).dump());
        break;
    case ACCOUNT_SIGNED:
        account.nextTime = now + 250; // no need to look on each frame
        Account_AskPresence(now);
        if (!Https_Busy()) {
            Account_AskPicture(now);
        }
        break;
    default:
        break;
    }
}

static qhandle_t Account_Handle(const std::string& version)
{
    const accountPicture_t *picture = version.empty() ? NULL : Account_Picture(version);

    if (!picture || picture->jpeg.empty() || !re.RegisterPicture) {
        return 0;
    }
    return re.RegisterPicture(va("textures/ovl/cuenta/%s", version.c_str()), (const byte *)picture->jpeg.data(), picture->jpeg.size());
}

qhandle_t Account_OwnPicture(void)
{
    return account.state == ACCOUNT_SIGNED ? Account_Handle(account.user.avatar) : 0;
}

static const accountUser_t *Account_Player(int clientNum)
{
    const accountUser_t *user;

    if (account.state != ACCOUNT_SIGNED || clientNum < 0 || clientNum >= MAX_CLIENTS || clc.demoplaying) {
        return NULL;
    }
    if (clientNum == clc.clientNum) {
        return &account.user;
    }
    user = &account.players[clientNum];
    return !user->id.empty() && user->nick == Account_Nick(clientNum) ? user : NULL;
}

qhandle_t Account_PlayerPicture(int clientNum)
{
    const accountUser_t *user = Account_Player(clientNum);

    if (!user || (user != &account.user && !Account_PicturesCvar()->integer)) {
        return 0;
    }
    return Account_Handle(user->avatar);
}

const char *Account_PlayerName(int clientNum)
{
    const accountUser_t *user = Account_Player(clientNum);

    return user ? user->name.c_str() : "";
}

const playerStats_t *Account_PlayerStats(int clientNum)
{
    const accountUser_t *user = Account_Player(clientNum);

    return user && user->counted ? &user->stats : NULL;
}

void Account_Init(void)
{
    // From the command line only, so that a server or a script can not move the account to another place
    overlord_url     = Cvar_Get("overlord_url", ACCOUNT_URL, CVAR_INIT);
    overlord_browser = Cvar_Get("overlord_browser", "1", 0);
    Account_PicturesCvar();

    // The command line takes // as the start of a comment, so a local service is written as 127.0.0.1:port.
    // Something that is not valid never falls back to the real service
    account.origin = overlord_url->string;
    if (account.origin.compare(0, 10, "127.0.0.1:") == 0) {
        account.origin.insert(0, "http://");
    }
    Account_Load();
}

void Account_Shutdown(void)
{
    Https_Cancel();
    account.request = REQUEST_NONE;
}
