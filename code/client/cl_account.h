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

// Account of Overlord: name and picture for the other players.
// The game never sees a password: the browser approves a code.

typedef enum {
    ACCOUNT_NONE,
    ACCOUNT_ASKING,  // for a code
    ACCOUNT_WAITING, // for the page
    ACCOUNT_SIGNED
} accountState_t;

typedef struct {
    accountState_t state;
    const char    *name;
    const char    *id;
    const char    *code;
    const char    *message;
    int            seconds; // left for the code
    const playerStats_t *stats; // NULL until the service sends them
} accountInfo_t;

void Account_Init(void);
void Account_Frame(void);
void Account_Shutdown(void);

accountInfo_t Account_Info(void);
void          Account_Connect(void);
void          Account_Cancel(void);
void          Account_SignOut(void);
void          Account_OpenCodePage(void);
void          Account_OpenAccountPage(void);
void          Account_Refresh(void); // after changing something in the page

qhandle_t Account_OwnPicture(void);
cvar_t   *Account_PicturesCvar(void);

// For the game module. 0 or "" when the player has none
qhandle_t   Account_PlayerPicture(int clientNum);
const char *Account_PlayerName(int clientNum);
const playerStats_t *Account_PlayerStats(int clientNum);
