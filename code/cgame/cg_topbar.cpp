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
// Bar at the top of the screen for free for all, with the five best players.
// The frags come from the "scores" command. As some servers do not answer it
// often, the death messages keep the count between two answers.

#include "cg_modern_ui.h"
#include "../qcommon/hud_parts.h"

#define TB_TOP       7.0f
#define TB_HEIGHT    62.0f
#define TB_MIDDLE    (TB_TOP + TB_HEIGHT * 0.5f)
#define TB_MAX_WIDTH 1240.0f
#define TB_MIN_WIDTH 780.0f
#define TB_SLANT     32.0f  // width of the ends, which are not stretched
#define TB_MODE      134.0f // left part, with the mode
#define TB_CLOCK     134.0f // right part, with the time
#define TB_SLOT_GAP  7.0f
#define TB_SLOT      38.0f
#define TB_OWN_WIDTH 230.0f
#define TB_OWN_SIZE  30.0f
#define TB_PLACES    5

typedef struct {
    int client;
    int kills;
} topPlayer_t;

static struct {
    topPlayer_t players[MAX_CLIENTS]; // best first
    int         count;
} tb;

static const vec4_t tbOpaque = {1.0f, 1.0f, 1.0f, 1.0f};
static const vec4_t tbWhite  = {0.95f, 0.95f, 0.93f, 1.0f};
static const vec4_t tbGray   = {0.74f, 0.73f, 0.70f, 1.0f};
static const vec4_t tbLine   = {0.60f, 0.55f, 0.44f, 0.55f};
static const vec4_t tbFill   = {0.02f, 0.02f, 0.025f, 0.55f};
static const vec4_t tbOwn    = {0.46f, 0.32f, 0.06f, 0.85f};

// Gold, silver, bronze, and the rest
static const vec4_t tbPlace[4] = {
    {0.98f, 0.80f, 0.30f, 1.0f},
    {0.78f, 0.80f, 0.84f, 1.0f},
    {0.80f, 0.50f, 0.27f, 1.0f},
    {0.50f, 0.49f, 0.47f, 1.0f},
};

qboolean CG_TopBarEnabled(void)
{
    return (qboolean)(cgs.gametype == GT_FFA && CG_TopBarsWanted());
}

void CG_ResetTopBar(void)
{
    memset(&tb, 0, sizeof(tb));
}

static int TB_Find(int client)
{
    int i;

    for (i = 0; i < tb.count; i++) {
        if (tb.players[i].client == client) {
            return i;
        }
    }

    return -1;
}

// Who reaches the frags of another one stays below
static void TB_Sort(void)
{
    int i, j;

    for (i = 1; i < tb.count; i++) {
        const topPlayer_t player = tb.players[i];

        for (j = i; j > 0 && tb.players[j - 1].kills < player.kills; j--) {
            tb.players[j] = tb.players[j - 1];
        }
        tb.players[j] = player;
    }
}

static topPlayer_t *TB_Player(int client)
{
    int index = TB_Find(client);

    if (index == -1) {
        index                    = tb.count++;
        tb.players[index].client = client;
        tb.players[index].kills  = 0;
    }

    return &tb.players[index];
}

int TB_PlayerKills(int client)
{
    const int index = TB_Find(client);

    return index == -1 ? 0 : tb.players[index].kills;
}

void CG_TopBarNewMatch(void)
{
    int i;

    for (i = 0; i < tb.count; i++) {
        tb.players[i].kills = 0;
    }
}

void TB_ScoresReceived(const int *clients, const int *kills, int count)
{
    int i;

    tb.count = count;
    for (i = 0; i < count; i++) {
        tb.players[i].client = clients[i];
        tb.players[i].kills  = kills[i];
    }
    TB_Sort();
}

static void TB_AddKills(int client, int kills)
{
    TB_Player(client)->kills += kills;
    TB_Sort();
}

// The expansions send both names
void CG_TopBarDeath(const char *attackerName, const char *victimName, const char *text)
{
    int found = -1;
    int i;

    if (!CG_TopBarEnabled()) {
        return;
    }

    if (!strcmp(attackerName, "x")) {
        // Nobody else did it
        attackerName = victimName;
        if (!strstr(text, "himself") && !strstr(text, "his own")) {
            return;
        }
    }

    for (i = 0; i < MAX_CLIENTS; i++) {
        if (cg.clientinfo[i].name[0] && !strcmp(cg.clientinfo[i].name, attackerName)) {
            if (found != -1) {
                // Two players with the same name, wait for the scores
                return;
            }
            found = i;
        }
    }

    if (found != -1) {
        TB_AddKills(found, attackerName == victimName ? -1 : 1);
    }
}

// The base game sends a sentence: the victim, what happened, and the attacker
void CG_TopBarDeathText(int victim, const char *text)
{
    size_t length = 0;
    int    found  = -1;
    int    i;

    if (victim == -1) {
        KF_Add(-1, -1, text);
        return;
    }

    text += strlen(cg.clientinfo[victim].name);
    for (i = 0; i < MAX_CLIENTS; i++) {
        const char  *name = cg.clientinfo[i].name;
        const size_t size = strlen(name);
        const char  *at;

        if (!size || i == victim || size < length) {
            continue;
        }

        for (at = strstr(text, name); at; at = strstr(at + 1, name)) {
            if (at[-1] == ' ' && (!at[size] || strchr(" '\n", at[size]))) {
                found  = size == length ? -1 : i;
                length = size;
                break;
            }
        }
    }

    KF_Add(victim, found, text);
    if (!CG_TopBarEnabled()) {
        return;
    }

    if (found != -1) {
        TB_AddKills(found, 1);
    } else if (!length && (strstr(text, "himself") || strstr(text, "his own"))) {
        TB_AddKills(victim, -1);
    }
}

static void TB_Update(void)
{
    const playerState_t *ps = &cg.snap->ps;
    int                  i, kept;

    for (i = 0, kept = 0; i < tb.count; i++) {
        const clientInfo_t *info = &cg.clientinfo[tb.players[i].client];

        // The server also lists who only watches
        if (info->name[0] && info->team != TEAM_SPECTATOR
            && (tb.players[i].client != ps->clientNum || !(ps->pm_flags & PMF_SPECTATING))) {
            tb.players[kept++] = tb.players[i];
        }
    }
    tb.count = kept;

    // The own frags are in every snapshot
    if (!(ps->pm_flags & PMF_SPECTATING) && ps->clientNum >= 0 && ps->clientNum < MAX_CLIENTS) {
        TB_Player(ps->clientNum)->kills = ps->stats[STAT_KILLS];
        TB_Sort();
    }

    CG_UpdateScores();
}

static void TB_DrawPlayer(int index, float x, float y, float w, float h)
{
    const topPlayer_t *player = &tb.players[index];
    const qboolean     own    = (qboolean)(player->client == cg.snap->ps.clientNum);
    const qboolean     leader = (qboolean)(index == 0 && player->kills > 0);
    const qboolean     icon   = (qboolean)(w > 145.0f);
    const float       *color  = tbPlace[player->kills > 0 ? Q_min(index, 3) : 3];
    const float        middle = y + h * 0.5f;
    const char        *place  = va("%i", index + 1);
    const char        *name   = cg.clientinfo[player->client].name;
    char               kills[16];
    float              pixels = 18.0f;
    float              left   = x + 8.0f;
    float              room;

    Com_sprintf(kills, sizeof(kills), "%i", player->kills);

    SB_Frame(SB_ART "relleno", x, y, w, h, 9.0f, own ? tbOwn : tbFill);
    SB_Frame(SB_ART "borde", x, y, w, h, 9.0f, color);

    if (icon) {
        if (leader) {
            SB_Icon(SB_ART "laurel", x + 24.0f, middle, 50.0f, color);
        }
        SB_Icon(SB_ART "casco-aliado", x + 24.0f, middle, 25.0f, leader ? color : tbGray);
        left = x + (leader ? 53.0f : 43.0f);
    }

    SB_Text(&sbTitle, place, left, middle, 20.0f, SB_LEFT, player->kills > 0 && index < 3 ? color : tbGray);
    left += SB_TextWidth(&sbTitle, place, 20.0f) + 8.0f;
    SB_Text(&sbTitle, kills, x + w - 9.0f - SB_TextWidth(&sbTitle, kills, 21.0f), middle, 21.0f, SB_LEFT, leader ? color : tbWhite);

    // A long name gets smaller before it is cut
    room = x + w - 17.0f - SB_TextWidth(&sbTitle, kills, 21.0f) - left;
    while (pixels > 13.0f && SB_TextWidth(&sbText, name, pixels) > room) {
        pixels -= 1.0f;
    }
    SB_TextFit(&sbText, name, left, middle, pixels, room, leader ? color : tbWhite);
}

static void TB_Line(float x)
{
    cgi.R_SetColor(tbLine);
    cgi.R_DrawBox(x * sbScale, (TB_TOP + 12.0f) * sbScale, 1.5f * sbScale, (TB_HEIGHT - 24.0f) * sbScale);
}

static float TB_Width(float screenWidth)
{
    // The compass and the score of the game do not change their size with the screen
    return Q_clamp_float(screenWidth - 400.0f / sbScale, TB_MIN_WIDTH, TB_MAX_WIDTH);
}

// Place of the player when it is not between the best ones, or -1
static int TB_OwnBelow(void)
{
    const int index = TB_Find(cg.snap->ps.clientNum);

    return index >= TB_PLACES && !cg.showScores ? index : -1;
}

float CG_TopBarBottom(void)
{
    return TB_TOP + TB_HEIGHT + 3.0f + (TB_OwnBelow() != -1 ? TB_OWN_SIZE + 3.0f : 0.0f);
}

void CG_DrawTopBar(void)
{
    qhandle_t shader;
    float     center, width, x, slot;
    int       i, own;

    if (!cg.snap || !CG_TopBarEnabled()) {
        return;
    }

    TB_Update();
    SB_BeginDraw();
    center = cgs.glconfig.vidWidth / sbScale * 0.5f;
    width  = TB_Width(center * 2.0f);
    x      = center - width * 0.5f;
    if (!cgi.HUD_Begin(HUD_TOPBAR, x * sbScale, TB_TOP * sbScale, width * sbScale, TB_HEIGHT * sbScale)) {
        return;
    }

    shader = cgi.R_RegisterShaderNoMip(SB_ART "barra-top");
    if (shader) {
        cgi.R_SetColor(tbOpaque);
        SB_Part(x, TB_TOP, TB_SLANT, TB_HEIGHT, 0.0f, 0.0f, 0.25f, 1.0f, shader);
        SB_Part(x + TB_SLANT, TB_TOP, width - TB_SLANT * 2.0f, TB_HEIGHT, 0.25f, 0.0f, 0.75f, 1.0f, shader);
        SB_Part(x + width - TB_SLANT, TB_TOP, TB_SLANT, TB_HEIGHT, 0.75f, 0.0f, 1.0f, 1.0f, shader);
    }

    SB_Icon(SB_ART "mira", x + 46.0f, TB_MIDDLE, 38.0f, tbOpaque);
    SB_Text(&sbTitle, "FFA", x + 96.0f, TB_MIDDLE - 9.0f, 25.0f, SB_CENTER, tbWhite);
    SB_Text(&sbText, "Top 5", x + 96.0f, TB_MIDDLE + 15.0f, 16.0f, SB_CENTER, tbPlace[0]);
    TB_Line(x + TB_MODE - 5.0f);
    TB_Line(x + width - TB_CLOCK + 5.0f);

    slot = (width - TB_MODE - TB_CLOCK) / TB_PLACES;
    for (i = 0; i < TB_PLACES && i < tb.count; i++) {
        TB_DrawPlayer(
            i,
            x + TB_MODE + slot * i + TB_SLOT_GAP * 0.5f,
            TB_MIDDLE - TB_SLOT * 0.5f,
            slot - TB_SLOT_GAP,
            TB_SLOT
        );
    }

    if (cg.matchStartTime == -1) {
        SB_Text(&sbText, "Esperando", x + width - 72.0f, TB_MIDDLE - 10.0f, 17.0f, SB_CENTER, tbWhite);
        SB_Text(&sbText, "jugadores", x + width - 72.0f, TB_MIDDLE + 10.0f, 17.0f, SB_CENTER, tbWhite);
    } else if (cgs.matchEndTime) {
        const int seconds = Q_max(0, (cgs.matchEndTime - cg.time) / 1000);

        SB_Icon(SB_ART "cronometro", x + width - 108.0f, TB_MIDDLE - 1.0f, 26.0f, tbGray);
        SB_Text(
            &sbTitle,
            va("%02i:%02i", seconds / 60, seconds % 60),
            x + width - 58.0f,
            TB_MIDDLE,
            27.0f,
            SB_CENTER,
            tbWhite
        );
    } else {
        SB_Text(&sbText, "Sin l\xEDmite", x + width - 72.0f, TB_MIDDLE - 10.0f, 17.0f, SB_CENTER, tbGray);
        SB_Text(&sbText, "de tiempo", x + width - 72.0f, TB_MIDDLE + 10.0f, 17.0f, SB_CENTER, tbGray);
    }

    own = TB_OwnBelow();
    if (own != -1) {
        TB_DrawPlayer(own, center - TB_OWN_WIDTH * 0.5f, TB_TOP + TB_HEIGHT + 3.0f, TB_OWN_WIDTH, TB_OWN_SIZE);
    }

    cgi.HUD_End();
}
