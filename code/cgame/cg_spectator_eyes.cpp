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
// Shows the game through the eyes of the player that is followed.
// Servers of the base game only send a camera behind the player, so the place of
// the eyes, the weapon and what the hands do come from the player that everybody sees.

#include "cg_local.h"
#include "../fgame/bg_local.h"

typedef struct {
    const char *model; // in models/weapons
    const char *name;
    int         weaponClass;
} heldWeapon_t;

static const heldWeapon_t heldWeapons[] = {
    {"bar",              "BAR",                     WEAPON_CLASS_MG     },
    {"bazooka",          "Bazooka",                 WEAPON_CLASS_HEAVY  },
    {"colt45",           "Colt 45",                 WEAPON_CLASS_PISTOL },
    {"kar98",            "Mauser KAR 98K",          WEAPON_CLASS_RIFLE  },
    {"kar98sniper",      "KAR98 - Sniper",          WEAPON_CLASS_RIFLE  },
    {"m1_garand",        "M1 Garand",               WEAPON_CLASS_RIFLE  },
    {"m2frag_grenade",   "Frag Grenade",            WEAPON_CLASS_GRENADE},
    {"mp40",             "MP40",                    WEAPON_CLASS_SMG    },
    {"mp44",             "StG 44",                  WEAPON_CLASS_MG     },
    {"p38",              "Walther P38",             WEAPON_CLASS_PISTOL },
    {"panzerschreck",    "Panzerschreck",           WEAPON_CLASS_HEAVY  },
    {"shotgun",          "Shotgun",                 WEAPON_CLASS_HEAVY  },
    {"silencedpistol",   "Hi-Standard Silenced",    WEAPON_CLASS_PISTOL },
    {"springfield",      "Springfield '03 Sniper",  WEAPON_CLASS_RIFLE  },
    {"steilhandgranate", "Stielhandgranate",        WEAPON_CLASS_GRENADE},
    {"thompsonsmg",      "Thompson",                WEAPON_CLASS_SMG    },
};

static struct {
    int      client; // -1 when the view is not from the eyes
    float    height;
    float    lean;
    float    speed;
    float    walked;
    int      anim;
    int      animChanges;
    int      bodyAnim;
    float    bodyTime;
} eyes = {-1};

static cvar_t *cg_spectatorEyes;

static qboolean SE_Wanted(void)
{
    if (!cg_spectatorEyes) {
        cg_spectatorEyes = cgi.Cvar_Get("cg_spectatorEyes", "1", CVAR_ARCHIVE);
    }

    return (qboolean)(cg_spectatorEyes->integer != 0);
}

void CG_ToggleSpectatorEyes(void)
{
    cgi.Cvar_Set("cg_spectatorEyes", SE_Wanted() ? "0" : "1");
}

qboolean CG_SpectatorEyesActive(void)
{
    return (qboolean)(eyes.client != -1);
}

void CG_ResetSpectatorEyes(void)
{
    eyes.client = -1;
}

// The player whose hands are seen
int CG_ViewClientNum(void)
{
    return eyes.client != -1 ? eyes.client : cg.snap->ps.clientNum;
}

// What a player has in the hands, or NULL. The weapon on the back uses other tags
static const heldWeapon_t *SE_HeldWeapon(int client)
{
    const centity_t *owner = &cg_entities[client];
    dtiki_t         *body  = cgi.R_Model_GetHandle(cgs.model_draw[owner->currentState.modelindex]);
    int              i;
    size_t           j;

    if (!owner->currentState.modelindex || !body) {
        return NULL;
    }

    for (i = 0; i < cg.snap->numEntities; i++) {
        const entityState_t *state = &cg.snap->entities[i];
        const char          *tag, *file;
        char                 name[MAX_QPATH];
        dtiki_t             *tiki;

        if (state->parent != client || state->number == client || !state->modelindex) {
            continue;
        }

        tag = cgi.Tag_NameForNum(body, state->tag_num & TAG_MASK);
        if (!tag || (Q_stricmp(tag, "tag_weapon_right") && Q_stricmp(tag, "tag_weapon_left"))) {
            continue;
        }

        tiki = cgi.R_Model_GetHandle(cgs.model_draw[state->modelindex]);
        if (!tiki) {
            continue;
        }

        file = strrchr(tiki->a->name, '/');
        COM_StripExtension(file ? file + 1 : tiki->a->name, name, sizeof(name));
        for (j = 0; j < ARRAY_LEN(heldWeapons); j++) {
            if (!Q_stricmp(name, heldWeapons[j].model)) {
                return &heldWeapons[j];
            }
        }
    }

    return NULL;
}

const char *CG_HeldWeaponName(int client, int *weaponClass)
{
    const heldWeapon_t *weapon = SE_HeldWeapon(client);

    *weaponClass = weapon ? weapon->weaponClass : 0;
    return weapon ? weapon->name : "";
}

// The animations of the body say what the hands do
static int SE_AnimOf(const char *name)
{
    static const struct {
        const char *part;
        int         anim;
    } parts[] = {
        {"_reload_loop",       VM_ANIM_RELOAD_SINGLE },
        {"_reload_end",        VM_ANIM_RELOAD_END    },
        {"_reload",            VM_ANIM_RELOAD        },
        {"_rechamber",         VM_ANIM_RECHAMBER     },
        {"_charge",            VM_ANIM_CHARGE        },
        {"_fire_secondary",    VM_ANIM_FIRE_SECONDARY},
        {"_fire",              VM_ANIM_FIRE          },
        {"_raise",             VM_ANIM_PULLOUT       },
        {"_lower",             VM_ANIM_PUTAWAY       },
    };
    size_t i;

    for (i = 0; i < ARRAY_LEN(parts); i++) {
        if (strstr(name, parts[i].part)) {
            return parts[i].anim;
        }
    }

    return VM_ANIM_IDLE;
}

static void SE_UpdateAnim(const entityState_t *state)
{
    dtiki_t *tiki     = cgi.R_Model_GetHandle(cgs.model_draw[state->modelindex]);
    int      anim     = VM_ANIM_IDLE;
    int      bodyAnim = -1;
    float    bodyTime = 0;
    int      i;

    for (i = 0; tiki && i < MAX_FRAMEINFOS; i++) {
        const char *name;

        if (state->frameInfo[i].weight <= 0 || state->frameInfo[i].index < 0) {
            continue;
        }

        name = cgi.Anim_NameForNum(tiki, state->frameInfo[i].index);
        if (name && SE_AnimOf(name) != VM_ANIM_IDLE) {
            anim     = SE_AnimOf(name);
            bodyAnim = state->frameInfo[i].index;
            bodyTime = state->frameInfo[i].time;
            break;
        }
    }

    // The same one again, as in automatic fire, starts from the beginning
    if (anim != eyes.anim || bodyAnim != eyes.bodyAnim || bodyTime < eyes.bodyTime) {
        eyes.anim = anim;
        eyes.animChanges++;
    }
    eyes.bodyAnim = bodyAnim;
    eyes.bodyTime = bodyTime;
}

// Weapon and animation for the hands on the screen
void CG_GetViewWeapon(viewWeapon_t *view)
{
    const playerState_t *ps = &cg.snap->ps;

    if (eyes.client != -1) {
        const heldWeapon_t *weapon = SE_HeldWeapon(eyes.client);

        view->name        = weapon ? weapon->name : "";
        view->weaponClass = weapon ? weapon->weaponClass : 0;
        view->anim        = eyes.anim;
        // Never the number of an own animation
        view->animChanged = 0x10000 + eyes.animChanges;
        view->hidden      = (qboolean)!weapon;
        return;
    }

    view->name        = ps->activeItems[1] >= 0 ? CG_ConfigString(CS_WEAPONS + ps->activeItems[1]) : "";
    view->weaponClass = ps->stats[STAT_EQUIPPED_WEAPON];
    view->anim        = ps->iViewModelAnim;
    view->animChanged = ps->iViewModelAnimChanged;
    view->hidden      = (qboolean)(ps->stats[STAT_INZOOM] || ps->stats[STAT_HEALTH] <= 0);
}

static float SE_Approach(float from, float to)
{
    return from + (to - from) * Q_clamp_float(cg.frametime * 0.0125f, 0.0f, 1.0f);
}

// Called when the camera of the server is in place. Returns qtrue if the view was changed
qboolean CG_SpectatorEyesView(vec3_t origin, vec3_t angles)
{
    const int  client  = cg.snap->ps.stats[STAT_INFOCLIENT];
    const int  before  = eyes.client;
    centity_t *cent;
    vec3_t     mins, maxs, right, start, delta;
    float      height, lean;
    trace_t    trace;

    eyes.client = -1;
    if (!SE_Wanted() || !CG_SpectatorHudActive() || !(cg.snap->ps.pm_flags & PMF_CAMERA_VIEW) || client < 0
        || client >= MAX_CLIENTS || client == cg.snap->ps.clientNum) {
        return qfalse;
    }

    cent = &cg_entities[client];
    if (!cent->currentValid || cent->currentState.eType != ET_PLAYER || !cent->currentState.modelindex
        || (cent->currentState.eFlags & (EF_DEAD | EF_CLIMBWALL))) {
        return qfalse;
    }

    CG_CalcEntityLerpPositions(cent);
    IntegerToBoundingBox(cent->currentState.solid, mins, maxs);
    height = maxs[2] > 80.0f ? DEFAULT_VIEWHEIGHT : maxs[2] > 30.0f ? CROUCH_VIEWHEIGHT : PRONE_VIEWHEIGHT;
    lean   = AngleNormalize180(cent->currentState.bone_angles[ARMS_TAG][2]) / 0.7f;

    VectorSubtract(cent->nextState.origin, cent->currentState.origin, delta);
    delta[2] = 0;
    if (before != client) {
        eyes.height   = height;
        eyes.lean     = lean;
        eyes.speed    = 0;
        eyes.bodyTime = 0;
        eyes.anim     = -1;
    }
    eyes.client = client;
    eyes.height = SE_Approach(eyes.height, height);
    eyes.lean   = SE_Approach(eyes.lean, lean);
    if (cent->interpolate && cg.nextSnap && cg.nextSnap->serverTime > cg.snap->serverTime) {
        const float speed = VectorLength(delta) * 1000.0f / (cg.nextSnap->serverTime - cg.snap->serverTime);

        eyes.speed = SE_Approach(eyes.speed, Q_min(speed, 300.0f));
    }
    eyes.walked += cg.frametime / 1000.0f * M_PI * 2.0f * (eyes.speed * 0.0015f + 0.9f);
    SE_UpdateAnim(&cent->currentState);

    // The camera looks a bit down, the arms have the real angle
    angles[PITCH] = AngleNormalize180(LerpAngle(
        cent->currentState.bone_angles[ARMS_TAG][0],
        cent->interpolate ? cent->nextState.bone_angles[ARMS_TAG][0] : cent->currentState.bone_angles[ARMS_TAG][0],
        cg.frameInterpolation
    ) - 8.0f);
    angles[ROLL]  = eyes.lean * 0.4f;

    VectorCopy(cent->lerpOrigin, start);
    start[2] += eyes.height;
    AngleVectors(angles, NULL, right, NULL);
    VectorMA(start, eyes.lean * 0.65f, right, origin);
    VectorSet(mins, -6, -6, -6);
    VectorSet(maxs, 6, 6, 6);
    CG_Trace(&trace, start, mins, maxs, origin, client, MASK_VIEWSOLID, qfalse, qtrue, "SpectatorEyes");
    VectorCopy(trace.endpos, origin);

    return qtrue;
}

// Puts the model of the hands so that its eyes are in the view
void CG_PlaceSpectatorHands(refEntity_t *model)
{
    const float amount = eyes.speed * 0.5f;
    const int   tag    = cgi.Tag_NumForName(model->tiki, "eyes bone");
    vec3_t      point;
    int         i;

    VectorCopy(model->origin, point);
    if (tag >= 0) {
        const orientation_t head = cgi.TIKI_Orientation(model, tag);

        for (i = 0; i < 3; i++) {
            VectorMA(point, head.origin[i], model->axis[i], point);
        }
    }

    for (i = 0; i < 3; i++) {
        model->origin[i] += cg.refdef.vieworg[i] - point[i];
    }
    VectorMA(model->origin, sin(eyes.walked) * amount * 0.005f, cg.refdef.viewaxis[1], model->origin);
    VectorMA(model->origin, sin(eyes.walked * 2.0f) * amount * 0.003f, cg.refdef.viewaxis[2], model->origin);
}
