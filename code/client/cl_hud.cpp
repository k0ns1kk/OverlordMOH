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
// Place, size, opacity and visibility of each part of the HUD.
// The parts draw themselves as always, and the renderer moves the result.

#include "cl_ui.h"
#include "cl_hud.h"

static const struct {
    const char *cvar;
    const char *name;
} hudParts[HUD_NUM_PARTS] = {
    {NULL,               ""                    },
    {"ui_hud_health",   "Vida y equipo"       },
    {"ui_hud_ammo",     "Munici\xF3n"         },
    {"ui_hud_compass",  "Minimapa o br\xFAjula"},
    {"ui_hud_weapons",  "Barra de armas"      },
    {"ui_hud_topbar",   "Marcador superior"   },
    {"ui_hud_kills",    "Avisos de bajas"     },
    {"ui_hud_chat",     "Chat"                },
    {"ui_hud_messages", "Notificaciones"      },
    {"ui_hud_score",    "Puntaje y l\xEDmites"},
};

#define HUD_DEFAULT "100 0 0 100 1"

static hudRect_t hudBase[HUD_NUM_PARTS];

const char *HUD_PartName(int part)
{
    return hudParts[part].name;
}

hudSettings_t HUD_Get(int part)
{
    hudSettings_t settings = {100, 0.0f, 0.0f, 100, 1};

    sscanf(
        Cvar_Get(hudParts[part].cvar, HUD_DEFAULT, CVAR_ARCHIVE)->string,
        "%i %f %f %i %i",
        &settings.scale,
        &settings.x,
        &settings.y,
        &settings.alpha,
        &settings.visible
    );
    // also false for what is not a number
    if (!(settings.x > -2.0f && settings.x < 2.0f)) {
        settings.x = 0.0f;
    }
    if (!(settings.y > -2.0f && settings.y < 2.0f)) {
        settings.y = 0.0f;
    }
    settings.scale = Q_clamp_int(settings.scale, HUD_SCALE_MIN, HUD_SCALE_MAX);
    settings.alpha = Q_clamp_int(settings.alpha, HUD_ALPHA_MIN, 100);
    return settings;
}

void HUD_Set(int part, const hudSettings_t& settings)
{
    Cvar_Set(
        Cvar_Get(hudParts[part].cvar, HUD_DEFAULT, CVAR_ARCHIVE)->name,
        va("%i %.4f %.4f %i %i", settings.scale, settings.x, settings.y, settings.alpha, settings.visible ? 1 : 0)
    );
}

void HUD_Reset(int part)
{
    Cvar_Set(Cvar_Get(hudParts[part].cvar, HUD_DEFAULT, CVAR_ARCHIVE)->name, HUD_DEFAULT);
}

// These do not depend on what is being shown, or there is nothing to ask for the place yet
static hudRect_t HUD_Base(int part)
{
    const float width  = uid.vidWidth;
    const float height = uid.vidHeight;
    const float sx     = uid.scaleRes[0];
    const float sy     = uid.scaleRes[1];
    hudRect_t   rect   = hudBase[part];

    if (part == HUD_WEAPONS) {
        rect.w = 384.0f * sx;
        rect.h = 64.0f * sy;
        rect.x = (width - rect.w) * 0.5f;
        rect.y = height - rect.h;
    } else if (part == HUD_SCORE) {
        rect.w = 216.0f * sx;
        rect.h = 52.0f * sy;
        rect.x = width - rect.w;
        rect.y = 0.0f;
    } else if (rect.w <= 0.0f) {
        const float unit = height / 941.0f;

        switch (part) {
        case HUD_HEALTH:
            rect = {0.0f, height - 136.0f * sy, 128.0f * sx, 136.0f * sy};
            break;
        case HUD_AMMO:
            rect = {width - 288.0f * sx, height - 151.0f * sy, 288.0f * sx, 151.0f * sy};
            break;
        case HUD_COMPASS:
            rect = {0.0f, 0.0f, 128.0f * sx, 128.0f * sy};
            break;
        case HUD_TOPBAR:
            rect = {width * 0.5f - 420.0f * unit, 7.0f * unit, 840.0f * unit, 62.0f * unit};
            break;
        case HUD_KILLS:
            rect = {width - 578.0f * unit, 80.0f * unit, 560.0f * unit, 222.0f * unit};
            break;
        case HUD_CHAT:
            rect = {128.0f * sx, 72.0f * unit, width * 0.5f, 120.0f * sy};
            break;
        default:
            rect = {20.0f, 72.0f * unit + 120.0f * sy, width - 40.0f, 128.0f * sy};
            break;
        }
    }
    return rect;
}

static float HUD_PlaceAxis(float pos, float size, float scale, float offset, float screen)
{
    const float middle = pos + size * 0.5f;
    // It grows from the edge that it is next to
    const float anchor = middle < screen * 0.34f ? 0.0f : middle > screen * 0.66f ? 1.0f : 0.5f;
    const float placed = pos + size * anchor * (1.0f - scale) + offset * screen;
    const float room   = screen - size * scale;

    // what was partially outside in the original place is left there
    return Q_clamp_float(placed, Q_min(0.0f, Q_min(room, pos)), Q_max(0.0f, room));
}

void HUD_Forget(int part)
{
    hudBase[part] = {0.0f, 0.0f, 0.0f, 0.0f};
}

qboolean HUD_PartUsed(int part)
{
    return (qboolean)(part != HUD_SCORE || !Cvar_Get("cg_roundBar", "1", CVAR_ARCHIVE)->integer
                      || !Cvar_Get("cg_modernScoreboard", "1", CVAR_ARCHIVE)->integer);
}

hudRect_t HUD_Placed(int part)
{
    const hudSettings_t settings = HUD_Get(part);
    const hudRect_t     base     = HUD_Base(part);
    const float         scale    = settings.scale / 100.0f;
    hudRect_t           rect;

    rect.x = HUD_PlaceAxis(base.x, base.w, scale, settings.x, uid.vidWidth);
    rect.y = HUD_PlaceAxis(base.y, base.h, scale, settings.y, uid.vidHeight);
    rect.w = base.w * scale;
    rect.h = base.h * scale;
    return rect;
}

void HUD_MoveTo(int part, float x, float y)
{
    hudSettings_t settings = HUD_Get(part);
    hudRect_t     origin;

    settings.x = settings.y = 0.0f;
    HUD_Set(part, settings);
    origin = HUD_Placed(part);

    x = Q_clamp_float(x, 0.0f, Q_max(0.0f, uid.vidWidth - origin.w));
    y = Q_clamp_float(y, 0.0f, Q_max(0.0f, uid.vidHeight - origin.h));
    settings.x = (x - origin.x) / uid.vidWidth;
    settings.y = (y - origin.y) / uid.vidHeight;
    HUD_Set(part, settings);
}

qboolean HUD_Begin(int part, float x, float y, float w, float h)
{
    const hudSettings_t settings = HUD_Get(part);

    if (w > 0.0f && h > 0.0f) {
        hudBase[part] = {x, y, w, h};
    }
    if (!settings.visible) {
        return qfalse;
    }

    if (re.Set2DTransform && (settings.scale != 100 || settings.x || settings.y || settings.alpha != 100)) {
        const hudRect_t base   = HUD_Base(part);
        const hudRect_t placed = HUD_Placed(part);
        const float     scale  = settings.scale / 100.0f;

        // the renderer counts from the bottom
        re.Set2DTransform(
            scale,
            placed.x - base.x * scale,
            uid.vidHeight * (1.0f - scale) - (placed.y - base.y * scale),
            settings.alpha / 100.0f
        );
    }
    re.Set2DWindow(0, 0, uid.vidWidth, uid.vidHeight, 0, uid.vidWidth, uid.vidHeight, 0, -1, 1);
    return qtrue;
}

void HUD_End(void)
{
    if (re.Set2DTransform) {
        re.Set2DTransform(1.0f, 0.0f, 0.0f, 1.0f);
    }
    re.Set2DWindow(0, 0, uid.vidWidth, uid.vidHeight, 0, uid.vidWidth, uid.vidHeight, 0, -1, 1);
    re.SetColor(NULL);
}
