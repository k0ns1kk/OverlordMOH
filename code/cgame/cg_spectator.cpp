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
// Spectator view: who is being followed, both teams with a number for each
// player, and names over the players in sight.
// The server only tells the health of the player that is followed, and changing
// of player is only possible with the "use" button, one step at a time.

#include "cg_modern_ui.h"
#include "../client/keycodes.h"

#define SP_LIST_Y      300.0f
#define SP_LIST_MARGIN 22.0f
#define SP_LIST_WIDTH  236.0f
#define SP_LIST_BOTTOM 770.0f
#define SP_CARD_WIDTH  420.0f
#define SP_CARD_Y      806.0f
#define SP_CARD_HEIGHT 78.0f
#define SP_NAME_RANGE  4096.0f

typedef struct {
    int count;
    int clients[MAX_CLIENTS]; // Allies first, in the order of the server
} spectatorList_t;

static struct {
    int      target; // client to reach, or -1
    int      pulses; // presses of the button that are left
    qboolean pressed;
    int      checkTime; // when the result of the presses must have arrived
    int      tries;
} sp = {-1};

static cvar_t *cg_spectatorHud;

static const vec4_t spWhite  = {0.95f, 0.95f, 0.93f, 1.0f};
static const vec4_t spGray   = {0.74f, 0.73f, 0.70f, 1.0f};
static const vec4_t spGold   = {0.98f, 0.80f, 0.36f, 1.0f};
static const vec4_t spDead   = {0.55f, 0.52f, 0.50f, 0.85f};
static const vec4_t spBack   = {0.03f, 0.035f, 0.04f, 0.66f};
static const vec4_t spOwn    = {0.42f, 0.29f, 0.06f, 0.82f};
static const vec4_t spTrack  = {1.0f, 1.0f, 1.0f, 0.16f};
static const vec4_t spGood   = {0.36f, 0.78f, 0.20f, 1.0f};
static const vec4_t spFair   = {0.92f, 0.74f, 0.15f, 1.0f};
static const vec4_t spBad    = {0.88f, 0.25f, 0.15f, 1.0f};
static const vec4_t spShadow = {0.0f, 0.0f, 0.0f, 0.75f};

static const vec4_t spTeam[2] = {
    {0.62f, 0.82f, 1.0f, 1.0f},
    {1.0f, 0.60f, 0.56f, 1.0f}
};

// The expansions use other buttons and have their own view
qboolean CG_SpectatorHudActive(void)
{
    if (!cg_spectatorHud) {
        cg_spectatorHud = cgi.Cvar_Get("cg_spectatorHud", "1", CVAR_ARCHIVE);
    }

    return (qboolean)(cg.snap && cg_spectatorHud->integer && cg_hud->integer && cg_protocol < PROTOCOL_MOHTA_MIN
                      && cgs.gametype != GT_SINGLE_PLAYER && (cg.snap->ps.pm_flags & PMF_SPECTATING));
}

// Team of a dead player who waits for the next round, or 0 for who only watches
static int SP_OwnTeam(void)
{
    const int team = cg.snap->ps.stats[STAT_TEAM];

    return team == TEAM_ALLIES || team == TEAM_AXIS ? team : 0;
}

static int SP_Followed(void)
{
    const int client = cg.snap->ps.stats[STAT_INFOCLIENT];

    return (cg.snap->ps.pm_flags & PMF_CAMERA_VIEW) && client >= 0 && client < MAX_CLIENTS ? client : -1;
}

// Who waits for the next round only gets the own team
static void SP_BuildList(spectatorList_t *list)
{
    const int own = SP_OwnTeam();
    int       team, i;

    list->count = 0;
    if (!CG_RoundBarEnabled()) {
        return;
    }

    for (team = TEAM_ALLIES; team <= TEAM_AXIS; team++) {
        if (own && own != team) {
            continue;
        }
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (CG_RoundBarTeam(i) == team) {
                list->clients[list->count++] = i;
            }
        }
    }
}

static qboolean SP_CanFollow(const spectatorList_t *list, int client)
{
    int i;

    for (i = 0; i < list->count; i++) {
        if (list->clients[i] == client) {
            return (qboolean)!CG_RoundBarDead(client);
        }
    }

    return qfalse;
}

// The server goes through the living players by their number
static int SP_StepsTo(const spectatorList_t *list, int target)
{
    const int from  = SP_Followed();
    int       steps = 0;
    int       i;

    for (i = 1; i <= MAX_CLIENTS; i++) {
        const int client = (from + i) % MAX_CLIENTS;

        if (SP_CanFollow(list, client)) {
            steps++;
        }
        if (client == target) {
            return steps;
        }
    }

    return 0;
}

static void SP_Follow(int target)
{
    spectatorList_t list;

    SP_BuildList(&list);
    if (target == SP_Followed() || !SP_CanFollow(&list, target)) {
        return;
    }

    sp.target    = target;
    sp.pulses    = SP_StepsTo(&list, target);
    sp.pressed   = qfalse;
    sp.checkTime = 0;
    sp.tries     = 0;
}

void CG_ResetSpectator(void)
{
    memset(&sp, 0, sizeof(sp));
    sp.target = -1;
}

// Called once for each command that is sent to the server
int CG_SpectatorButtonBits(void)
{
    spectatorList_t list;

    if (sp.target == -1) {
        return 0;
    }

    if (!CG_SpectatorHudActive()) {
        CG_ResetSpectator();
        return 0;
    }

    if (sp.pressed) {
        // it has to be released to count again
        sp.pressed = qfalse;
        if (!sp.pulses) {
            sp.checkTime = cg.time + cg.snap->ping + 150;
        }
        return 0;
    }

    if (sp.pulses) {
        sp.pulses--;
        sp.pressed = qtrue;
        return BUTTON_USE;
    }

    if (cg.time < sp.checkTime) {
        return 0;
    }

    // Somebody died on the way, or the server did not take every press
    SP_BuildList(&list);
    if (SP_Followed() == sp.target || ++sp.tries > 8 || !SP_CanFollow(&list, sp.target)) {
        CG_ResetSpectator();
        return 0;
    }
    sp.pulses = SP_StepsTo(&list, sp.target);
    // After a few rounds the lives that are known cannot be right, so one by one
    if (sp.tries > 3) {
        sp.pulses = 1;
    }

    return 0;
}

static void SP_FollowNext(int direction)
{
    const int       from = sp.target != -1 ? sp.target : SP_Followed();
    spectatorList_t list;
    int             start = direction > 0 ? -1 : 0;
    int             i;

    SP_BuildList(&list);
    for (i = 0; i < list.count; i++) {
        if (list.clients[i] == from) {
            start = i;
        }
    }

    for (i = 1; i <= list.count; i++) {
        const int client = list.clients[(start + direction * i + list.count * 2) % list.count];

        if (!CG_RoundBarDead(client)) {
            SP_Follow(client);
            return;
        }
    }
}

// Follows the player with that number in the lists
void CG_SpectatorFollow_f(void)
{
    spectatorList_t list;
    const int       number = atoi(cgi.Argv(1));

    if (!CG_SpectatorHudActive()) {
        return;
    }

    SP_BuildList(&list);
    if (number >= 1 && number <= list.count) {
        SP_Follow(list.clients[number - 1]);
    }
}

// The numbers and the wheel choose weapons, which a spectator does not have
qboolean CG_SpectatorKey(int key)
{
    spectatorList_t list;
    int             number;

    if (!CG_SpectatorHudActive()) {
        return qfalse;
    }

    SP_BuildList(&list);
    if (!list.count) {
        return qfalse;
    }

    if (key == K_MWHEELUP || key == K_MWHEELDOWN) {
        SP_FollowNext(key == K_MWHEELDOWN ? 1 : -1);
        return qtrue;
    }

    if (key < '0' || key > '9') {
        return qfalse;
    }

    number = key == '0' ? 10 : key - '0';
    if (number <= list.count) {
        SP_Follow(list.clients[number - 1]);
    }

    return qtrue;
}

static void SP_Box(float x, float y, float w, float h, const vec4_t color)
{
    cgi.R_SetColor(color);
    cgi.R_DrawBox(x * sbScale, y * sbScale, w * sbScale, h * sbScale);
}

static void SP_HealthBar(float x, float y, float w, float h, int health)
{
    const float part = Q_clamp_float(health / 100.0f, 0.0f, 1.0f);

    SP_Box(x, y, w, h, spTrack);
    SP_Box(x, y, w * part, h, health > 60 ? spGood : health > 25 ? spFair : spBad);
}

static void SP_DrawLists(float screenWidth)
{
    spectatorList_t list;
    int             total[2] = {0, 0};
    int             row[2]   = {0, 0};
    const int       followed = SP_Followed();
    // below the messages, which do not change their size with the screen
    const float     top = Q_max(SP_LIST_Y, 262.0f / sbScale);
    int             i;

    SP_BuildList(&list);
    for (i = 0; i < list.count; i++) {
        total[CG_RoundBarTeam(list.clients[i]) - TEAM_ALLIES]++;
    }

    for (i = 0; i < list.count; i++) {
        const int      client = list.clients[i];
        const int      team   = CG_RoundBarTeam(client);
        const int      side   = team - TEAM_ALLIES;
        const qboolean dead   = CG_RoundBarDead(client);
        const qboolean own    = (qboolean)(client == followed);
        const float    pitch  = Q_min(33.0f, (SP_LIST_BOTTOM - top) / total[side]);
        const float    size   = pitch / 33.0f;
        const float    x      = side ? screenWidth - SP_LIST_MARGIN - SP_LIST_WIDTH : SP_LIST_MARGIN;
        const float    y      = top + pitch * row[side]++;
        const float    middle = y + (pitch - 3.0f) * 0.5f;
        const float   *color  = dead ? spDead : own ? spGold : spWhite;

        SP_Box(x, y, SP_LIST_WIDTH, pitch - 3.0f, own ? spOwn : spBack);
        SP_Box(side ? x + SP_LIST_WIDTH - 3.0f : x, y, 3.0f, pitch - 3.0f, dead ? spDead : spTeam[side]);
        if (i < 10) {
            SB_Text(&sbText, va("%i", (i + 1) % 10), x + 18.0f, middle, 18.0f * size, SB_CENTER, dead ? spDead : spGray);
        }
        SB_PlayerIcon(team, dead, x + 44.0f, middle, 27.0f * size, dead ? spDead : spTeam[side]);
        SB_TextFit(
            &sbText, cg.clientinfo[client].name, x + 64.0f, middle, 18.0f * size, SP_LIST_WIDTH - 74.0f, color
        );
    }
}

static void SP_DrawCard(float center)
{
    const int   followed = SP_Followed();
    const float x        = center - SP_CARD_WIDTH * 0.5f;
    const char *hint;

    if (followed != -1) {
        const int     health = cg.snap->ps.stats[STAT_INFOCLIENT_HEALTH];
        const int     team   = CG_RoundBarEnabled() ? CG_RoundBarTeam(followed) : cg.clientinfo[followed].team;
        const float  *color  = team == TEAM_ALLIES ? spTeam[0] : team == TEAM_AXIS ? spTeam[1] : spWhite;

        SP_Box(x, SP_CARD_Y, SP_CARD_WIDTH, SP_CARD_HEIGHT, spBack);
        SP_Box(x, SP_CARD_Y, SP_CARD_WIDTH, 2.0f, color);
        SB_PlayerIcon(team, qfalse, x + 42.0f, SP_CARD_Y + 40.0f, 56.0f, color);
        SB_TextFit(
            &sbTitle,
            cg.clientinfo[followed].name,
            x + 82.0f,
            SP_CARD_Y + 27.0f,
            27.0f,
            SP_CARD_WIDTH - 100.0f,
            spWhite
        );
        SP_HealthBar(x + 82.0f, SP_CARD_Y + 51.0f, SP_CARD_WIDTH - 152.0f, 11.0f, health);
        SB_Text(&sbTitle, va("%i", health), x + SP_CARD_WIDTH - 36.0f, SP_CARD_Y + 56.0f, 24.0f, SB_CENTER, spWhite);
    }

    if (CG_RoundBarEnabled()) {
        hint = followed != -1 && !SP_OwnTeam() ? "N\xFAmeros o rueda: elegir jugador     Saltar: c\xE1mara libre"
                                              : "N\xFAmeros o rueda: elegir jugador";
    } else {
        int key1, key2;

        cgi.Key_GetKeysForCommand("+use", &key1, &key2);
        hint = va("%s: seguir a otro jugador", cgi.Key_KeynumToBindString(key1));
    }
    SB_Text(&sbText, hint, center + 1.0f, SP_CARD_Y + SP_CARD_HEIGHT + 20.0f, 17.0f, SB_CENTER, spShadow);
    SB_Text(&sbText, hint, center, SP_CARD_Y + SP_CARD_HEIGHT + 19.0f, 17.0f, SB_CENTER, spGray);
}

// Only for who does not play, and only over the players that are in sight
static void SP_DrawNames(void)
{
    const int followed = SP_Followed();
    int       i;

    if (SP_OwnTeam()) {
        return;
    }

    for (i = 0; i < cg.snap->numEntities; i++) {
        const entityState_t *state = &cg.snap->entities[i];
        const centity_t     *cent  = &cg_entities[state->number];
        vec3_t               top, dir;
        float                depth, sx, sy;
        trace_t              trace;

        if (state->number >= MAX_CLIENTS || state->eType != ET_PLAYER || state->number == followed
            || (state->eFlags & EF_DEAD) || !(state->eFlags & EF_ANY_TEAM)) {
            continue;
        }

        VectorCopy(cent->lerpOrigin, top);
        top[2] += 80.0f;
        VectorSubtract(top, cg.refdef.vieworg, dir);
        depth = DotProduct(dir, cg.refdef.viewaxis[0]);
        if (depth < 16.0f || depth > SP_NAME_RANGE) {
            continue;
        }

        CG_Trace(&trace, cg.refdef.vieworg, vec3_origin, vec3_origin, top, state->number, MASK_SOLID, qfalse, qfalse, "SP_DrawNames");
        if (trace.fraction < 1.0f && trace.entityNum != state->number) {
            continue;
        }

        sx = 0.5f - DotProduct(dir, cg.refdef.viewaxis[1]) / (depth * tan(DEG2RAD(cg.refdef.fov_x) * 0.5f)) * 0.5f;
        sy = 0.5f - DotProduct(dir, cg.refdef.viewaxis[2]) / (depth * tan(DEG2RAD(cg.refdef.fov_y) * 0.5f)) * 0.5f;
        if (sx < 0.0f || sx > 1.0f || sy < 0.0f || sy > 1.0f) {
            continue;
        }

        sx = sx * cgs.glconfig.vidWidth / sbScale;
        // above the icon of the team
        sy = sy * cgs.glconfig.vidHeight / sbScale - 42.0f;
        SB_Text(&sbText, cg.clientinfo[state->number].name, sx + 1.0f, sy + 1.0f, 18.0f, SB_CENTER, spShadow);
        SB_Text(
            &sbText,
            cg.clientinfo[state->number].name,
            sx,
            sy,
            18.0f,
            SB_CENTER,
            (state->eFlags & EF_ALLIES) ? spTeam[0] : spTeam[1]
        );
    }
}

void CG_DrawSpectatorHud(void)
{
    float screenWidth;

    if (!CG_SpectatorHudActive() || cg.showScores || (cg.snap->ps.pm_flags & (PMF_NO_HUD | PMF_INTERMISSION))) {
        return;
    }

    SB_BeginDraw();
    screenWidth = cgs.glconfig.vidWidth / sbScale;
    SP_DrawNames();
    SP_DrawLists(screenWidth);
    SP_DrawCard(screenWidth * 0.5f);
    cgi.R_SetColor(NULL);
}
