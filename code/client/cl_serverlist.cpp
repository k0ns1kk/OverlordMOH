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
// Servers known to the browser and the questions sent to them.

#include "cl_ui.h"
#include "cl_serverlist.h"
#include "../gamespy/goaceng.h"
#include "../gamespy/sv_gamespy.h"

#define SERVERS_FILE   "servidores.cfg"
#define MAX_RECENT     12
#define MAX_FAVORITES  100
#define ANSWER_TIME    900 // milliseconds to wait before asking again
#define MAX_TRIES      3
#define LAN_TIME       2500
#define LAN_FIRST_PORT 12203
#define LAN_PORTS      16

static serverEntry_t servers[MAX_SERVER_ENTRIES];
static int           numServers;
static GServerList   publicList;
static qboolean      publicBusy;
static int           lanTime; // when the local network was asked, 0 when it is not being asked

// Names come from other computers
static void Servers_CleanCopy(char *out, const char *in, int size)
{
    int length = 0;

    for (; *in && length < size - 1; in++) {
        const unsigned char c = *in;

        if (c >= 32 && c != 127 && c != '"' && c != '\\' && (length || c != ' ')) {
            out[length++] = c;
        }
    }
    while (length && out[length - 1] == ' ') {
        length--;
    }
    out[length] = 0;
}

static int Servers_ModeFromName(const char *mode)
{
    if (Q_stristr(mode, "free")) {
        return 1;
    } else if (Q_stristr(mode, "obj")) {
        return 4;
    } else if (Q_stristr(mode, "round")) {
        return 3;
    } else if (Q_stristr(mode, "team")) {
        return 2;
    }
    return 0;
}

static serverEntry_t *Servers_FindOrAdd(const netadr_t *adr)
{
    serverEntry_t *server;

    for (int i = 0; i < numServers; i++) {
        if (NET_CompareAdr(servers[i].adr, *adr)) {
            return &servers[i];
        }
    }
    if (numServers == MAX_SERVER_ENTRIES) {
        return NULL;
    }

    server = &servers[numServers++];
    Com_Memset(server, 0, sizeof(*server));
    server->adr = *adr;
    Q_strncpyz(server->address, NET_AdrToStringwPort(*adr), sizeof(server->address));
    return server;
}

static void Servers_Ask(serverEntry_t *server)
{
    static const char message[] = "\377\377\377\377\x02getinfo xxx";

    server->asked = Sys_Milliseconds();
    server->tries++;
    NET_SendPacket(NS_CLIENT, sizeof(message) - 1, message, server->adr);
}

static void Servers_Save(void)
{
    const fileHandle_t file = FS_FOpenFileWrite(SERVERS_FILE);

    if (!file) {
        return;
    }

    for (int i = 0; i < numServers; i++) {
        if (servers[i].favorite) {
            FS_Printf(file, "favorito \"%s\" \"%s\"\n", servers[i].address, servers[i].name);
        }
    }
    for (int order = 1; order <= MAX_RECENT; order++) {
        for (int i = 0; i < numServers; i++) {
            if (servers[i].recent == order) {
                FS_Printf(file, "reciente \"%s\" \"%s\"\n", servers[i].address, servers[i].name);
            }
        }
    }
    FS_FCloseFile(file);
}

static void Servers_Load(void)
{
    char *buffer;
    char *text;
    int   recent = 0;

    if (FS_ReadFile(SERVERS_FILE, (void **)&buffer) <= 0) {
        return;
    }

    text = buffer;
    while (text) {
        const qboolean favorite = (qboolean)!strcmp(COM_ParseExt(&text, qtrue), "favorito");
        serverEntry_t *server;

        if (!text) {
            break;
        }
        server = Servers_Add(COM_ParseExt(&text, qfalse));
        if (server) {
            Servers_CleanCopy(server->name, COM_ParseExt(&text, qfalse), sizeof(server->name));
            if (favorite) {
                server->favorite = qtrue;
            } else if (recent < MAX_RECENT) {
                server->recent = ++recent;
            }
        }
        SkipRestOfLine(&text);
    }
    FS_FreeFile(buffer);
}

static void Servers_PublicAnswer(GServerList list, int msg, void *instance, void *param1, void *param2)
{
    GServer        source = (GServer)param1;
    serverEntry_t *server;
    netadr_t       adr;
    const char    *version;

    if (msg != LIST_PROGRESS || param2 == (void *)-1
        || !NET_StringToAdr(va("%s:%i", ServerGetAddress(source), ServerGetIntValue(source, "hostport", PORT_SERVER)), &adr, NA_IP)) {
        return;
    }
    server = Servers_FindOrAdd(&adr);
    if (!server) {
        return;
    }

    Servers_CleanCopy(server->name, ServerGetStringValue(source, "hostname", ""), sizeof(server->name));
    Servers_CleanCopy(server->map, ServerGetStringValue(source, "mapname", ""), sizeof(server->map));
    Servers_CleanCopy(server->mode, ServerGetStringValue(source, "gametype", ""), sizeof(server->mode));
    version              = ServerGetStringValue(source, "gamever", "1.00");
    server->gametype     = Servers_ModeFromName(server->mode);
    server->players      = ServerGetIntValue(source, "numplayers", 0);
    server->maxPlayers   = ServerGetIntValue(source, "maxplayers", 0);
    server->ping         = ServerGetPing(source);
    server->otherVersion = (qboolean)(fabs(atof(version + (*version == 'd')) - com_target_shortversion->value) > 0.1f);
    server->answered     = qtrue;
    server->internet     = qtrue;
    server->asked        = 0;
}

void Servers_InfoPacket(netadr_t from, const char *info)
{
    serverEntry_t *server = NULL;
    const char    *version;

    for (int i = 0; i < numServers && !server; i++) {
        if (servers[i].asked && NET_CompareAdr(servers[i].adr, from)) {
            server = &servers[i];
        }
    }
    if (!server && lanTime && Sys_IsLANAddress(from)) {
        server = Servers_FindOrAdd(&from);
        if (server) {
            server->lan   = qtrue;
            server->asked = lanTime;
        }
    }
    if (!server) {
        // nobody asked it
        return;
    }

    Servers_CleanCopy(server->name, Info_ValueForKey(info, "hostname"), sizeof(server->name));
    Servers_CleanCopy(server->map, Info_ValueForKey(info, "mapname"), sizeof(server->map));
    Servers_CleanCopy(server->mode, Info_ValueForKey(info, "gametypestring"), sizeof(server->mode));
    server->gametype = atoi(Info_ValueForKey(info, "gametype"));
    if (server->gametype < 1 || server->gametype > 4) {
        server->gametype = 0;
    }
    // Read at once, its buffer is used again by the next ones
    version              = Info_ValueForKey(info, "gamever");
    server->otherVersion = (qboolean)(*version && fabs(atof(version + (*version == 'd')) - com_target_shortversion->value) > 0.1f);
    server->players      = atoi(Info_ValueForKey(info, "clients"));
    server->maxPlayers   = atoi(Info_ValueForKey(info, "sv_maxclients"));
    server->ping         = Q_max(Sys_Milliseconds() - server->asked, 1);
    server->answered     = qtrue;
    server->asked        = 0;
}

static void Servers_AskNetwork(void)
{
    static const char message[] = "\377\377\377\377\x02getinfo xxx";
    netadr_t          to;

    Com_Memset(&to, 0, sizeof(to));
    to.type = NA_BROADCAST;
    for (int i = 0; i < LAN_PORTS; i++) {
        to.port = BigShort((short)(LAN_FIRST_PORT + i));
        NET_SendPacket(NS_CLIENT, sizeof(message) - 1, message, to);
    }
    lanTime = Sys_Milliseconds();
}

static void Servers_AskPublicList(void)
{
    char filter[1] = {0};

    if (publicList) {
        if (ServerListState(publicList) != sl_idle) {
            return;
        }
        ServerListClear(publicList);
        ServerListFree(publicList);
    }

    publicList = ServerListNew(
        GS_GetCurrentGameName(), GS_GetCurrentGameName(), GS_GetCurrentGameKey(), 20, (void *)&Servers_PublicAnswer, 1, NULL
    );
    publicBusy = (qboolean)(publicList && !ServerListUpdate2(publicList, qtrue, filter, qt_status));
}

void Servers_Refresh(serverSource_t source)
{
    int kept = 0;

    if (Servers_Busy(source)) {
        return;
    }

    for (int i = 0; i < numServers; i++) {
        serverEntry_t *server = &servers[i];

        if (Servers_In(server, source)) {
            server->answered = qfalse;
            server->tries    = 0;
            server->asked    = 0;
        }
        if (source == SOURCE_INTERNET) {
            server->internet = qfalse;
        } else if (source == SOURCE_LAN) {
            server->lan = qfalse;
        }
        // The ones that are nowhere else are forgotten
        if (server->internet || server->lan || server->favorite || server->recent) {
            if (kept != i) {
                servers[kept] = *server;
            }
            kept++;
        }
    }
    numServers = kept;

    if (source == SOURCE_INTERNET) {
        Servers_AskPublicList();
    } else if (source == SOURCE_LAN) {
        Servers_AskNetwork();
    } else {
        for (int i = 0; i < numServers; i++) {
            if (Servers_In(&servers[i], source)) {
                Servers_Ask(&servers[i]);
            }
        }
    }
}

void Servers_Frame(void)
{
    const int now = Sys_Milliseconds();

    if (publicList && publicBusy) {
        ServerListThink(publicList);
        publicBusy = (qboolean)(ServerListState(publicList) != sl_idle);
    }
    if (lanTime && now - lanTime > LAN_TIME) {
        lanTime = 0;
    }

    for (int i = 0; i < numServers; i++) {
        serverEntry_t *server = &servers[i];

        if (server->asked && now - server->asked > ANSWER_TIME) {
            if (server->tries < MAX_TRIES) {
                Servers_Ask(server);
            } else {
                server->asked = 0;
            }
        }
    }
}

void Servers_Stop(void)
{
    if (publicList && publicBusy) {
        ServerListHalt(publicList);
        ServerListThink(publicList);
        publicBusy = (qboolean)(ServerListState(publicList) != sl_idle);
    }
}

qboolean Servers_Busy(serverSource_t source)
{
    if (source == SOURCE_INTERNET) {
        return publicBusy;
    } else if (source == SOURCE_LAN) {
        return (qboolean)(lanTime != 0);
    }

    for (int i = 0; i < numServers; i++) {
        if (servers[i].asked && Servers_In(&servers[i], source)) {
            return qtrue;
        }
    }
    return qfalse;
}

int Servers_Count(void)
{
    return numServers;
}

serverEntry_t *Servers_Get(int index)
{
    return index >= 0 && index < numServers ? &servers[index] : NULL;
}

serverEntry_t *Servers_Find(const char *address)
{
    for (int i = 0; i < numServers; i++) {
        if (!strcmp(servers[i].address, address)) {
            return &servers[i];
        }
    }
    return NULL;
}

qboolean Servers_In(const serverEntry_t *server, serverSource_t source)
{
    switch (source) {
    case SOURCE_INTERNET:
        return server->internet;
    case SOURCE_FAVORITES:
        return server->favorite;
    case SOURCE_RECENT:
        return (qboolean)(server->recent != 0);
    default:
        return server->lan;
    }
}

serverEntry_t *Servers_Add(const char *address)
{
    netadr_t adr;

    if (!*address || !NET_StringToAdr(address, &adr, NA_IP)) {
        return NULL;
    }
    if (!adr.port) {
        adr.port = BigShort(PORT_SERVER);
    }
    return Servers_FindOrAdd(&adr);
}

void Servers_SetFavorite(serverEntry_t *server, qboolean favorite)
{
    int count = 0;

    for (int i = 0; i < numServers; i++) {
        count += servers[i].favorite;
    }
    if (favorite && count >= MAX_FAVORITES) {
        return;
    }

    server->favorite = favorite;
    if (favorite && !server->answered && !server->asked) {
        server->tries = 0;
        Servers_Ask(server);
    }
    Servers_Save();
}

void Servers_Played(serverEntry_t *server)
{
    const int last = server->recent ? server->recent : MAX_RECENT + 1;

    for (int i = 0; i < numServers; i++) {
        if (servers[i].recent && servers[i].recent < last && ++servers[i].recent > MAX_RECENT) {
            servers[i].recent = 0;
        }
    }
    server->recent = 1;
    Servers_Save();
}

void Servers_Init(void)
{
    numServers = 0;
    lanTime    = 0;
    Servers_Load();
}

void Servers_Shutdown(void)
{
    if (publicList) {
        Servers_Stop();
        if (ServerListState(publicList) == sl_idle) {
            ServerListClear(publicList);
        }
        ServerListFree(publicList);
        publicList = NULL;
        publicBusy = qfalse;
    }
}
