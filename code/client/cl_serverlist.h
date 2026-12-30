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
#pragma once

// Servers known to the browser: the public list, the local network, the favorites and the last ones played.

#define MAX_SERVER_ENTRIES 1024

typedef struct serverEntry_s {
    netadr_t adr;
    char     address[32]; // ip:port
    char     name[64];
    char     map[64];
    char     mode[32];
    int      gametype; // 0 when it is not one of the game
    int      players, maxPlayers;
    int      ping;
    qboolean answered;
    qboolean otherVersion;
    qboolean internet, lan, favorite;
    int      recent; // order in which it was played, 0 for never
    int      asked;  // time of the last question, 0 when none is waiting
    int      tries;
} serverEntry_t;

typedef enum {
    SOURCE_INTERNET,
    SOURCE_FAVORITES,
    SOURCE_RECENT,
    SOURCE_LAN,
    NUM_SOURCES
} serverSource_t;

void           Servers_Init(void);
void           Servers_Shutdown(void);
void           Servers_Frame(void);
void           Servers_Refresh(serverSource_t source);
void           Servers_Stop(void);
qboolean       Servers_Busy(serverSource_t source);
int            Servers_Count(void);
serverEntry_t *Servers_Get(int index);
serverEntry_t *Servers_Find(const char *address);
qboolean       Servers_In(const serverEntry_t *server, serverSource_t source);
// NULL when the address is not valid
serverEntry_t *Servers_Add(const char *address);
void           Servers_SetFavorite(serverEntry_t *server, qboolean favorite);
void           Servers_Played(serverEntry_t *server);
void           Servers_InfoPacket(netadr_t from, const char *info);
