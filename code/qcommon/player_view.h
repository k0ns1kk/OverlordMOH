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
// Limits of the view and shape of the custom crosshair, shared by the game
// view and the settings panel so that the preview is what the player gets.

#pragma once

#include "q_shared.h"

// Same limits for everyone, seeing more to the sides is an advantage
#define VIEW_FOV_MIN 80
#define VIEW_FOV_MAX 100

typedef enum {
    CROSSHAIR_ORIGINAL, // image of the game
    CROSSHAIR_CROSS,
    CROSSHAIR_T,
    CROSSHAIR_DOT,
    CROSSHAIR_NUM_STYLES
} crosshairStyle_t;

typedef struct {
    const char *name;
    const char *value; // default
    int         min;
    int         max;
} crosshairSetting_t;

typedef enum {
    CROSSHAIR_STYLE,
    CROSSHAIR_COLOR,
    CROSSHAIR_LENGTH,
    CROSSHAIR_THICKNESS,
    CROSSHAIR_GAP,
    CROSSHAIR_ALPHA,
    CROSSHAIR_CENTER,
    CROSSHAIR_OUTLINE,
    CROSSHAIR_NUM_SETTINGS
} crosshairSettingId_t;

static const crosshairSetting_t crosshairSettings[CROSSHAIR_NUM_SETTINGS] = {
    {"cg_crosshairStyle",     "0",   0,  CROSSHAIR_NUM_STYLES - 1},
    {"cg_crosshairColor",     "0",   0,  7                       },
    {"cg_crosshairLength",    "7",   2,  20                      },
    {"cg_crosshairThickness", "2",   1,  6                       },
    {"cg_crosshairGap",       "4",   0,  15                      },
    {"cg_crosshairAlpha",     "100", 30, 100                     },
    {"cg_crosshairCenter",    "0",   0,  1                       },
    {"cg_crosshairOutline",   "1",   0,  1                       },
};

static const vec3_t crosshairColors[8] = {
    {1.00f, 1.00f, 1.00f},
    {0.20f, 1.00f, 0.25f},
    {0.10f, 0.95f, 1.00f},
    {1.00f, 0.92f, 0.15f},
    {1.00f, 0.55f, 0.10f},
    {1.00f, 0.20f, 0.20f},
    {1.00f, 0.35f, 0.90f},
    {0.05f, 0.05f, 0.05f},
};

typedef struct {
    int x, y, w, h; // pixels
} crosshairRect_t;

#define CROSSHAIR_MAX_RECTS 5

static ID_INLINE int Crosshair_Clamp(crosshairSettingId_t id, int value)
{
    const crosshairSetting_t *setting = &crosshairSettings[id];

    return value < setting->min ? setting->min : value > setting->max ? setting->max : value;
}

// The sizes are for a screen of 1080 lines
static ID_INLINE int Crosshair_Pixels(int size, int screenHeight)
{
    const int pixels = (int)(size * screenHeight / 1080.0f + 0.5f);

    return size > 0 && pixels < 1 ? 1 : pixels;
}

// Rectangles around the center, returns how many
static ID_INLINE int Crosshair_Build(
    const int values[CROSSHAIR_NUM_SETTINGS],
    int       centerX,
    int       centerY,
    int       screenHeight,
    crosshairRect_t rects[CROSSHAIR_MAX_RECTS]
)
{
    const int style  = Crosshair_Clamp(CROSSHAIR_STYLE, values[CROSSHAIR_STYLE]);
    const int length = Crosshair_Pixels(Crosshair_Clamp(CROSSHAIR_LENGTH, values[CROSSHAIR_LENGTH]), screenHeight);
    const int thick  = Crosshair_Pixels(Crosshair_Clamp(CROSSHAIR_THICKNESS, values[CROSSHAIR_THICKNESS]), screenHeight);
    const int gap    = Crosshair_Pixels(Crosshair_Clamp(CROSSHAIR_GAP, values[CROSSHAIR_GAP]), screenHeight);
    const int left   = centerX - thick / 2;
    const int top    = centerY - thick / 2;
    int       count  = 0;

#define CROSSHAIR_ADD(rx, ry, rw, rh) \
    do {                              \
        rects[count].x = (rx);        \
        rects[count].y = (ry);        \
        rects[count].w = (rw);        \
        rects[count].h = (rh);        \
        count++;                      \
    } while (0)

    if (style == CROSSHAIR_CROSS || style == CROSSHAIR_T) {
        CROSSHAIR_ADD(left - gap - length, top, length, thick);
        CROSSHAIR_ADD(left + thick + gap, top, length, thick);
        CROSSHAIR_ADD(left, top + thick + gap, thick, length);
        if (style == CROSSHAIR_CROSS) {
            CROSSHAIR_ADD(left, top - gap - length, thick, length);
        }
    }
    if (style == CROSSHAIR_DOT || (style != CROSSHAIR_ORIGINAL && values[CROSSHAIR_CENTER])) {
        CROSSHAIR_ADD(left, top, thick, thick);
    }
#undef CROSSHAIR_ADD

    return count;
}
