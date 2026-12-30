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
// Spectator view: both teams at the top with a number for each player, the kills,
// who is being followed, and names over the players in sight.
// The server only tells the health of the player that is followed, and changing
// of player is only possible with the "use" button, one step at a time.

#include "cg_modern_ui.h"
#include "../qcommon/hud_parts.h"
#include "../client/keycodes.h"

#define SP_BAR_Y       8.0f
#define SP_TILE_MAX    62.0f
#define SP_CENTER_HALF 58.0f
#define SP_BAR_BOTTOM  112.0f
#define SP_CARD_WIDTH  620.0f
#define SP_CARD_Y      818.0f
#define SP_CARD_HEIGHT 72.0f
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
static const vec4_t spBack   = {0.03f, 0.035f, 0.04f, 0.74f};
static const vec4_t spOwnTile  = {0.36f, 0.27f, 0.09f, 0.92f};
static const vec4_t spDeadTile = {0.05f, 0.05f, 0.05f, 0.70f};
static const vec4_t spTile[2]  = {
    {0.07f, 0.16f, 0.27f, 0.82f},
    {0.29f, 0.09f, 0.09f, 0.82f}
};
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

    if (key == K_MOUSE2) {
        CG_ToggleSpectatorEyes();
        return qtrue;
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

static const float *SP_HealthColor(int health)
{
    return health > 60 ? spGood : health > 25 ? spFair : spBad;
}

static void SP_HealthBar(float x, float y, float w, float h, int health)
{
    SP_Box(x, y, w, h, spTrack);
    SP_Box(x, y, w * Q_clamp_float(health / 100.0f, 0.0f, 1.0f), h, SP_HealthColor(health));
}

static void SP_TextRight(const sbFont_t *font, const char *text, float x, float y, float pixels, const vec4_t color)
{
    SB_Text(font, text, x - SB_TextWidth(font, text, pixels), y, pixels, SB_LEFT, color);
}

static void SP_ShadowText(const sbFont_t *font, const char *text, float x, float y, float pixels, const vec4_t color)
{
    SB_Text(font, text, x + 1.5f, y + 1.5f, pixels, SB_CENTER, spShadow);
    SB_Text(font, text, x, y, pixels, SB_CENTER, color);
}

float CG_SpectatorBarBottom(void)
{
    return SP_BAR_BOTTOM;
}

// One player: picture, key, kills and name
static void SP_DrawTile(int client, int number, float x, float size)
{
    const int      team  = CG_RoundBarTeam(client);
    const int      side  = team - TEAM_ALLIES;
    const qboolean dead  = CG_RoundBarDead(client);
    const qboolean own   = (qboolean)(client == SP_Followed());
    const float    part  = size / SP_TILE_MAX;
    const float    inner = size - 5.0f;
    const float    mid   = x + size * 0.5f;
    const int      kills = SB_PlayerKills(client);

    if (own) {
        SP_Box(x, SP_BAR_Y - 2.5f, size, size, spGold);
    }
    SP_Box(x + 2.5f, SP_BAR_Y, inner, inner, own ? spOwnTile : dead ? spDeadTile : spTile[side]);
    SB_PlayerFace(client, team, dead, mid, SP_BAR_Y + inner * 0.54f, inner * 0.80f, inner * 0.72f, dead ? spDead : spTeam[side]);
    if (!own) {
        SP_Box(x + 2.5f, SP_BAR_Y + inner - 3.0f, inner, 3.0f, dead ? spDead : spTeam[side]);
    }

    if (number && number <= 10) {
        SB_Text(&sbTitle, va("%i", number % 10), x + 10.0f * part + 1.0f, SP_BAR_Y + 9.0f * part, 14.0f * part + 1.0f, SB_CENTER, dead ? spDead : spWhite);
    }
    if (kills > 0) {
        const char *text = va("%i", kills);
        const float left = x + size - 8.0f * part - SB_TextWidth(&sbTitle, text, 14.0f);

        SB_Icon(SB_ART "craneo", left - 7.0f, SP_BAR_Y + 9.0f * part, 11.0f, spWhite);
        SB_Text(&sbTitle, text, left, SP_BAR_Y + 9.0f * part, 14.0f, SB_LEFT, spWhite);
    }
    if (size > 44.0f) {
        char  name[64];

        Q_strncpyz(name, cg.clientinfo[client].name, sizeof(name));
        while (name[0] && SB_TextWidth(&sbText, name, 14.0f) > size - 2.0f) {
            name[strlen(name) - 1] = 0;
        }
        SP_ShadowText(&sbText, name, mid, SP_BAR_Y + size + 5.0f, 14.0f, dead ? spGray : own ? spGold : spWhite);
    }
}

static void SP_DrawBar(float center)
{
    spectatorList_t list;
    const int       own = SP_OwnTeam();
    int             team, i, j, seconds;

    SP_BuildList(&list);
    for (team = TEAM_ALLIES; team <= TEAM_AXIS; team++) {
        const int   side  = team - TEAM_ALLIES;
        const float dir   = side ? 1.0f : -1.0f;
        const int   score = RB_TeamScore(side);
        int         total = 0, alive = 0, row = 0;
        float       size, x;

        for (i = 0; i < MAX_CLIENTS; i++) {
            if (CG_RoundBarTeam(i) == team) {
                total++;
                alive += !CG_RoundBarDead(i);
            }
        }

        // the compass is at the left
        size = Q_min(SP_TILE_MAX, (center - SP_CENTER_HALF - 130.0f) / Q_max(total, 1));
        x    = side ? center + SP_CENTER_HALF + 6.0f : center - SP_CENTER_HALF - 6.0f - size * total;
        for (i = 0; i < MAX_CLIENTS; i++) {
            int number = 0;

            if (CG_RoundBarTeam(i) != team) {
                continue;
            }
            for (j = 0; j < list.count; j++) {
                if (list.clients[j] == i) {
                    number = j + 1;
                }
            }
            SP_DrawTile(i, own && own != team ? 0 : number, x + size * row++, size);
        }

        SP_Box(side ? center : center - SP_CENTER_HALF, SP_BAR_Y - 8.0f, SP_CENTER_HALF, 100.0f, spBack);
        SB_Text(&sbTitle, score < 0 ? "-" : va("%i", score), center + dir * 29.0f, SP_BAR_Y + 49.0f, 32.0f, SB_CENTER, spTeam[side]);
        SB_PlayerIcon(team, qfalse, center + dir * 29.0f - 10.0f, SP_BAR_Y + 78.0f, 17.0f, spTeam[side]);
        SB_Text(&sbTitle, va("%i", alive), center + dir * 29.0f + 6.0f, SP_BAR_Y + 78.0f, 17.0f, SB_LEFT, spTeam[side]);
    }

    if (cg.matchStartTime == -1 || !cgs.matchEndTime) {
        SB_Text(&sbText, cg.matchStartTime == -1 ? "En espera" : "En juego", center, SP_BAR_Y + 15.0f, 18.0f, SB_CENTER, spWhite);
    } else {
        seconds = Q_max(0, (cgs.matchEndTime - cg.time) / 1000);
        SB_Text(&sbTitle, va("%i:%02i", seconds / 60, seconds % 60), center, SP_BAR_Y + 15.0f, 32.0f, SB_CENTER, seconds < 30 ? spBad : spWhite);
    }
}

static const char *SP_WeaponIcon(const char *name, int weaponClass)
{
    if (strstr(name, "Sniper")) {
        return SB_ART "arma-mira";
    }
    if (!strcmp(name, "Shotgun")) {
        return SB_ART "arma-escopeta";
    }

    switch (weaponClass) {
    case WEAPON_CLASS_PISTOL:
        return SB_ART "arma-pistola";
    case WEAPON_CLASS_RIFLE:
        return SB_ART "arma-fusil";
    case WEAPON_CLASS_SMG:
        return SB_ART "arma-subfusil";
    case WEAPON_CLASS_MG:
        return SB_ART "arma-ametralladora";
    case WEAPON_CLASS_GRENADE:
        return SB_ART "arma-granada";
    case WEAPON_CLASS_HEAVY:
        return SB_ART "arma-cohete";
    }

    return NULL;
}

static const char *SP_WeaponKind(const char *name, int weaponClass)
{
    if (strstr(name, "Sniper")) {
        return "Francotirador";
    }
    if (!strcmp(name, "Shotgun")) {
        return "Escopeta";
    }

    switch (weaponClass) {
    case WEAPON_CLASS_PISTOL:
        return "Pistola";
    case WEAPON_CLASS_RIFLE:
        return "Fusil";
    case WEAPON_CLASS_SMG:
        return "Subfusil";
    case WEAPON_CLASS_MG:
        return "Ametralladora";
    case WEAPON_CLASS_GRENADE:
        return "Granada";
    }

    return "Lanzacohetes";
}

static void SP_DrawCard(float center)
{
    const int   followed = SP_Followed();
    const float left     = center - SP_CARD_WIDTH * 0.5f;
    const float right    = center + SP_CARD_WIDTH * 0.5f;
    const float middle   = SP_CARD_Y + SP_CARD_HEIGHT * 0.5f;
    char        hint[256];

    if (followed != -1) {
        const int    health = cg.snap->ps.stats[STAT_INFOCLIENT_HEALTH];
        const int    team   = CG_RoundBarEnabled() ? CG_RoundBarTeam(followed) : cg.clientinfo[followed].team;
        const float *color  = team == TEAM_ALLIES ? spTeam[0] : team == TEAM_AXIS ? spTeam[1] : spGold;
        int          weaponClass;
        const char  *weapon = CG_HeldWeaponName(followed, &weaponClass);
        const char  *icon   = SP_WeaponIcon(weapon, weaponClass);

        SP_Box(left, SP_CARD_Y, SP_CARD_WIDTH, SP_CARD_HEIGHT, spBack);
        SP_Box(left, SP_CARD_Y, 4.0f, SP_CARD_HEIGHT, color);
        SP_Box(right - 4.0f, SP_CARD_Y, 4.0f, SP_CARD_HEIGHT, color);

        SB_TextFit(&sbTitle, cg.clientinfo[followed].name, left + 22.0f, middle - 13.0f, 26.0f, SP_CARD_WIDTH * 0.5f - 90.0f, color);
        SB_Text(&sbText, va("Kills: %i", CG_TopBarEnabled() ? TB_PlayerKills(followed) : SB_PlayerKills(followed)), left + 22.0f, middle + 17.0f, 18.0f, SB_LEFT, spGray);
        if (weapon[0]) {
            SP_TextRight(&sbTitle, weapon, right - 22.0f, middle - 13.0f, 21.0f, spWhite);
            SP_TextRight(&sbText, SP_WeaponKind(weapon, weaponClass), right - 22.0f, middle + 17.0f, 18.0f, spGray);
        }

        SB_Icon(SB_ART "retrato", center, middle - 8.0f, 104.0f, color);
        SB_PlayerFace(followed, team, qfalse, center, middle - 8.0f, 68.0f, 88.0f, color);

        // At the sides, as big as in any modern game
        SB_Icon(SB_ART "vida", left - 172.0f, middle - 6.0f, 28.0f, SP_HealthColor(health));
        SB_Text(&sbTitle, va("%i", health), left - 148.0f, middle - 6.0f, 50.0f, SB_LEFT, SP_HealthColor(health));
        SP_HealthBar(left - 186.0f, middle + 25.0f, 150.0f, 7.0f, health);
        if (icon) {
            SB_Pic(icon, right + 32.0f, middle - 43.0f, 168.0f, 84.0f, spShadow);
            SB_Pic(icon, right + 30.0f, middle - 45.0f, 168.0f, 84.0f, spWhite);
        }
    }

    if (CG_RoundBarEnabled()) {
        Q_strncpyz(hint, "Rueda o n\xFAmeros: elegir jugador", sizeof(hint));
    } else {
        int key1, key2;

        cgi.Key_GetKeysForCommand("+use", &key1, &key2);
        Com_sprintf(hint, sizeof(hint), "%s: seguir a otro jugador", cgi.Key_KeynumToBindString(key1));
    }
    if (followed != -1) {
        Q_strcat(
            hint,
            sizeof(hint),
            CG_SpectatorEyesActive() ? "      Clic derecho: ver desde atr\xE1s" : "      Clic derecho: ver por sus ojos"
        );
        if (!SP_OwnTeam()) {
            Q_strcat(hint, sizeof(hint), "      Saltar: c\xE1mara libre");
        }
    }
    SP_ShadowText(&sbText, hint, center, SP_CARD_Y + SP_CARD_HEIGHT + 22.0f, 17.0f, spGray);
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

qboolean CG_SpectatorHudShown(void)
{
    return (qboolean)(CG_SpectatorHudActive() && !cg.showScores
                      && !(cg.snap->ps.pm_flags & (PMF_NO_HUD | PMF_INTERMISSION)));
}

void CG_DrawSpectatorHud(void)
{
    float screenWidth;

    if (!CG_SpectatorHudShown()) {
        return;
    }

    SB_BeginDraw();
    screenWidth = cgs.glconfig.vidWidth / sbScale;
    SP_DrawNames();
    if (CG_RoundBarEnabled()
        && cgi.HUD_Begin(
            HUD_TOPBAR,
            (screenWidth * 0.5f - 420.0f) * sbScale,
            SP_BAR_Y * sbScale,
            840.0f * sbScale,
            (SP_BAR_BOTTOM - SP_BAR_Y) * sbScale
        )) {
        SP_DrawBar(screenWidth * 0.5f);
        cgi.HUD_End();
    }
    SP_DrawCard(screenWidth * 0.5f);
    cgi.R_SetColor(NULL);
}
