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

typedef enum {
    NOTICE_INFO,
    NOTICE_ENTER,
    NOTICE_LEAVE,
    NOTICE_ALLIES,
    NOTICE_AXIS,
    NOTICE_EVENT,
    NOTICE_VOTE,
    NOTICE_WARNING,
    NOTICE_CHAT, // only in the history
    NOTICE_NUM_KINDS
} noticeKind_t;

#define NOTICE_TEXT    220
#define NOTICE_HISTORY 100

typedef struct {
    int  kind;
    int  hour, minute;
    char text[NOTICE_TEXT];
} noticePast_t;

// false when the notices are off, or in the campaign
qboolean Notices_Active(void);
// Takes a message of the server, without its color. false when it has to be shown as always
qboolean Notices_Print(const char *text, qboolean colored);
void     Notices_Chat(const char *text);
void     Notices_Add(int kind, const char *text);
void     Notices_Draw(void);

// 0 is the newest one
int                 Notices_NumPast(void);
const noticePast_t *Notices_Past(int index);
const float        *Notices_Color(int kind);
void                Notices_DrawIcon(int kind, float x, float y, float size);
