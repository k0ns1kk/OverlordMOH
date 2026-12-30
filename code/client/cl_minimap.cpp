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
// Minimap in the place of the compass.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_hud.h"
#include "cl_minimap.h"

extern cvar_t *ui_compass;

#define MINI_X      8.0f
#define MINI_Y      8.0f
#define MINI_SIZE   176.0f
#define MINI_BORDER 9.0f
#define MINI_RANGE  1200.0f // from the player to the edge
#define MINI_PAIN   1500    // msec

// What the server sends when there is no objective
#define NO_OBJECTIVE_LEFT   1730
#define NO_OBJECTIVE_CENTER 1800
#define NO_OBJECTIVE_RIGHT  1870

static const vec4_t miniWhite = {1.0f, 1.0f, 1.0f, 1.0f};
static const vec4_t miniNorth = {0.96f, 0.93f, 0.85f, 1.0f};
static const vec4_t miniGoal  = {0.98f, 0.76f, 0.26f, 1.0f};
static const vec4_t miniShade = {0.03f, 0.03f, 0.035f, 1.0f};

cvar_t *Minimap_Cvar(void)
{
    return Cvar_Get("ui_minimap", "1", CVAR_ARCHIVE);
}

qboolean Minimap_Enabled(void)
{
    return (qboolean)(Minimap_Cvar()->integer && re.PrepareMinimap && re.DrawMinimap);
}

static qboolean Minimap_Wanted(void)
{
    return (qboolean)(Minimap_Enabled() && cge && clc.state == CA_ACTIVE && cl.snap.valid && ui_compass->integer
                      && HUD_Get(HUD_COMPASS).visible && !(cl.snap.ps.pm_flags & PMF_INTERMISSION));
}

void Minimap_Corner(float *width, float *height)
{
    const float edge = 40.0f * Ovl_Scale();
    hudRect_t   rect;

    *width = *height = 0.0f;
    if (Minimap_Wanted()) {
        rect = HUD_Placed(HUD_COMPASS);
        if (rect.x < edge && rect.y < edge) {
            *width  = Q_min(rect.x + rect.w, uid.vidWidth * 0.3f);
            *height = rect.y + rect.h;
        }
    }
}

void Minimap_Prepare(void)
{
    trace_t trace;
    vec3_t  eye, down;

    if (!Minimap_Wanted()) {
        return;
    }

    cge->CG_EyePosition(&eye);
    VectorCopy(eye, down);
    down[2] -= 4096.0f;
    // the floor and not the feet, so that a jump changes nothing
    CM_BoxTrace(&trace, eye, down, vec3_origin, vec3_origin, 0, CONTENTS_SOLID, qfalse);
    re.PrepareMinimap(eye, trace.startsolid || trace.fraction == 1.0f ? eye[2] - 82.0f : trace.endpos[2]);
}

// Clockwise, from the top of the circle
static void Minimap_Turned(const char *name, float x, float y, float size, float degrees, const vec4_t color)
{
    const qhandle_t shader = re.RegisterShaderNoMip(name);
    const float     scale  = Ovl_Scale();
    const float     angle  = DEG2RAD(degrees);

    if (shader) {
        re.SetColor(color);
        re.DrawStretchPic2(
            (x - size * 0.5f) * scale,
            (y - size * 0.5f) * scale,
            size * scale,
            size * scale,
            0.0f,
            0.0f,
            1.0f,
            1.0f,
            cos(angle),
            sin(angle),
            shader
        );
    }
}

static void Minimap_DrawPain(float x, float y, float yaw)
{
    static int last = -1;
    static int time = -MINI_PAIN;
    const int  pain = cl.snap.ps.stats[STAT_DAMAGEDIR];

    if (pain != last) {
        // the first value is not a shot
        time = last < 0 ? -MINI_PAIN : cls.realtime;
        last = pain;
    }
    if (cls.realtime - time < MINI_PAIN) {
        const vec4_t color = {1.0f, 1.0f, 1.0f, 1.0f - (float)(cls.realtime - time) / MINI_PAIN};

        Minimap_Turned(OVL_ART "mapa-golpe", x, y, MINI_SIZE, AngleSubtract(yaw, pain / 10.0f + 180.0f), color);
    }
}

void Minimap_Draw(void)
{
    const float scale  = Ovl_Scale();
    const float x      = MINI_X + MINI_SIZE * 0.5f;
    const float y      = MINI_Y + MINI_SIZE * 0.5f;
    const float radius = MINI_SIZE * 0.5f - MINI_BORDER;
    const int  *stats  = cl.snap.ps.stats;
    vec3_t      eye, angles;
    float       north;

    if (!Minimap_Wanted()
        || !HUD_Begin(HUD_COMPASS, MINI_X * scale, MINI_Y * scale, MINI_SIZE * scale, MINI_SIZE * scale)) {
        return;
    }

    cge->CG_EyePosition(&eye);
    cge->CG_EyeAngles(&angles);
    re.DrawMinimap(x * scale, y * scale, radius * scale, eye, angles[YAW], MINI_RANGE);
    Ovl_Pic(OVL_ART "mapa-aro", MINI_X, MINI_Y, MINI_SIZE, MINI_SIZE, miniWhite);

    north = DEG2RAD(AngleSubtract(angles[YAW], stats[STAT_COMPASSNORTH] / 182.0f));
    Ovl_Text("N", x + sin(north) * (radius - 11.0f) + 1.0f, y - cos(north) * (radius - 11.0f) + 1.0f, 21.0f, 0.5f, miniShade, qtrue);
    Ovl_Text("N", x + sin(north) * (radius - 11.0f), y - cos(north) * (radius - 11.0f), 21.0f, 0.5f, miniNorth, qtrue);

    if (stats[STAT_OBJECTIVELEFT] != NO_OBJECTIVE_LEFT || stats[STAT_OBJECTIVECENTER] != NO_OBJECTIVE_CENTER
        || stats[STAT_OBJECTIVERIGHT] != NO_OBJECTIVE_RIGHT) {
        Minimap_Turned(OVL_ART "mapa-objetivo", x, y, MINI_SIZE, stats[STAT_OBJECTIVECENTER] / 10.0f - 180.0f, miniGoal);
    }
    Minimap_DrawPain(x, y, angles[YAW]);
    Ovl_Pic(OVL_ART "mapa-jugador", x - 13.0f, y - 13.0f, 26.0f, 26.0f, miniWhite);
    HUD_End();
}
