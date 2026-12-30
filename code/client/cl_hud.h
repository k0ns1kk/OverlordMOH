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

#include "../qcommon/hud_parts.h"

#define HUD_SCALE_MIN 50
#define HUD_SCALE_MAX 200
#define HUD_ALPHA_MIN 20

typedef struct {
    int   scale; // percentage
    float x, y;  // from its original place, in fractions of the screen
    int   alpha; // percentage
    int   visible;
} hudSettings_t;

typedef struct {
    float x, y, w, h; // pixels
} hudRect_t;

#ifdef __cplusplus
extern "C" {
#endif

// What is drawn until HUD_End goes to the place that the player chose.
// The rectangle is the original one in pixels. Without a size, the last one of that part is used.
// false when the player hid it, then HUD_End must not be called
qboolean HUD_Begin(int part, float x, float y, float w, float h);
void     HUD_End(void);

#ifdef __cplusplus
}
#endif

const char   *HUD_PartName(int part);
hudSettings_t HUD_Get(int part);
void          HUD_Set(int part, const hudSettings_t& settings);
void          HUD_Reset(int part);
// Where the part is on the screen with the settings of the player
hudRect_t HUD_Placed(int part);
// false for the original score while the bar at the top takes its place
qboolean  HUD_PartUsed(int part);
// Its size is another one from now on, take it again when it is drawn
void      HUD_Forget(int part);
// Moves the part so that its corner is there, inside of the screen
void HUD_MoveTo(int part, float x, float y);
