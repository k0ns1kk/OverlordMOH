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
// Bar at the top of the screen with the state of the round.
// Everything comes from what any server sends: the player list, the "scores"
// command, the death messages and the team stats.

#include "cg_modern_ui.h"
#include "../qcommon/hud_parts.h"

#define RB_TOP         7.0f
#define RB_HEIGHT      62.0f
#define RB_HALF_WIDTH  420.0f
#define RB_SIDE_WIDTH  370.0f
#define RB_ICONS_X     84.0f
#define RB_ICONS_WIDTH 186.0f
#define RB_SCORE_X     322.0f
#define RB_BOTTOM      (RB_TOP + RB_HEIGHT + 3.0f)
#define RB_JOIN_TIME   30000 // default of g_allowjointime

typedef struct {
    int      teamScore[2];
    int      round;
    qboolean scoresKnown;
    qboolean dead[MAX_CLIENTS];
    int      team[MAX_CLIENTS];
    int      listedTeam[MAX_CLIENTS]; // from the player list, to notice who joins or changes team
    int      eventTime;               // last time that something only the server can tell happened
    int      answeredTime;            // when the last answered request was sent
    int      requestTime;
    int      startTime; // of the round
    qboolean waiting;   // for players, before the first round
} roundBar_t;

static roundBar_t rb;
static cvar_t    *cg_roundBar;

static const vec4_t rbWhite = {0.95f, 0.95f, 0.93f, 1.0f};
static const vec4_t rbGray  = {0.80f, 0.80f, 0.78f, 1.0f};

static const vec4_t rbAlive[2] = {
    {0.62f, 0.80f, 0.97f, 1.0f},
    {0.97f, 0.50f, 0.47f, 1.0f}
};
static const vec4_t rbDead[2] = {
    {0.62f, 0.80f, 0.97f, 0.42f},
    {0.97f, 0.50f, 0.47f, 0.42f}
};

qboolean CG_TopBarsReplaceScore(void)
{
    if (!cg_roundBar) {
        cg_roundBar = cgi.Cvar_Get("cg_roundBar", "1", CVAR_ARCHIVE);
    }

    return (qboolean)(cg_roundBar->integer && CG_UseModernScoreboard());
}

qboolean CG_TopBarsWanted(void)
{
    return (qboolean)(cg_hud->integer && CG_TopBarsReplaceScore());
}

qboolean CG_RoundBarEnabled(void)
{
    return (qboolean)(cgs.gametype > GT_FFA && CG_TopBarsWanted());
}

int CG_RoundBarBottom(void)
{
    if (!cg.snap || (!CG_RoundBarEnabled() && !CG_TopBarEnabled())) {
        return 0;
    }

    SB_BeginDraw();
    if (CG_TopBarEnabled()) {
        return (int)(CG_TopBarBottom() * sbScale);
    }
    return (int)((CG_SpectatorHudShown() ? CG_SpectatorBarBottom() : RB_BOTTOM) * sbScale);
}

static qboolean RB_HasRounds(void)
{
    return (qboolean)(cgs.gametype >= GT_TEAM_ROUNDS);
}

// These servers ignore any command sent less than a second after another one.
// The client holds the player's commands after a request, so it is only done
// when a short wait cannot hurt
static qboolean RB_ServerDropsCommands(void)
{
    const char *value = Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "sv_floodProtect");

    return (qboolean)(!value[0] || atoi(value));
}

static qboolean RB_IsPlaying(void)
{
    const playerState_t *ps = &cg.snap->ps;

    return (qboolean)(!(ps->pm_flags & PMF_SPECTATING) && ps->stats[STAT_HEALTH] > 0);
}

static int RB_TeamOf(int clientNum)
{
    const int team = cg.clientinfo[clientNum].name[0] ? cg.clientinfo[clientNum].team : TEAM_NONE;

    return team == TEAM_ALLIES || team == TEAM_AXIS ? team : TEAM_NONE;
}

static qboolean RB_NeedsScores(void)
{
    int i;

    // Who has not chosen a weapon yet counts as dead, and nothing tells when they start
    if (RB_HasRounds() && cg.time - rb.startTime < RB_JOIN_TIME + 5000 && cg.time - rb.answeredTime > 5000) {
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (rb.team[i] && rb.dead[i]) {
                return qtrue;
            }
        }
    }

    return (qboolean)(!rb.scoresKnown || rb.eventTime >= rb.answeredTime);
}

void CG_ResetRoundBar(void)
{
    CG_ResetTopBar();
    CG_ResetKillFeed();
    memset(&rb, 0, sizeof(rb));
    rb.startTime = cg.time;
}

// The server restarts the map for each round and everybody plays again
void CG_RoundBarNewRound(void)
{
    CG_TopBarNewMatch();
    memset(rb.dead, 0, sizeof(rb.dead));
    rb.round       = 0;
    rb.eventTime   = cg.time;
    rb.requestTime = cg.time;
    rb.startTime   = cg.time;
}

static void RB_PlayerDied(int clientNum)
{
    rb.eventTime = cg.time;

    // Without rounds they respawn, and only the server knows when
    if (clientNum != -1 && RB_HasRounds() && rb.team[clientNum]) {
        rb.dead[clientNum] = qtrue;
    }
}

void CG_RoundBarDeath(const char *victimName)
{
    int found = -1;
    int i;

    for (i = 0; i < MAX_CLIENTS; i++) {
        if (rb.team[i] && !rb.dead[i] && !strcmp(cg.clientinfo[i].name, victimName)) {
            if (found != -1) {
                // Two players with the same name, wait for the scores
                found = -1;
                break;
            }
            found = i;
        }
    }

    RB_PlayerDied(found);
}

// The longest name wins, as one can be the beginning of another
static int RB_FindSubject(const char *text, qboolean alivePlayers)
{
    size_t length = 0;
    int    found  = -1;
    int    i;

    for (i = 0; i < MAX_CLIENTS; i++) {
        const char  *name = cg.clientinfo[i].name;
        const size_t size = strlen(name);

        if (!size || (alivePlayers && (!rb.team[i] || rb.dead[i])) || strncmp(text, name, size) || text[size] != ' ') {
            continue;
        }
        if (size > length) {
            length = size;
            found  = i;
        } else if (size == length) {
            found = -1;
        }
    }

    return found;
}

static void RB_PlayerMoved(int clientNum, int team)
{
    rb.eventTime = cg.time;
    if (clientNum != -1) {
        KF_ResetStreak(clientNum);
    }
    if (clientNum != -1 && rb.team[clientNum] != team) {
        rb.team[clientNum] = team;
        // Who arrives late waits for the next round
        rb.dead[clientNum] =
            (qboolean)(RB_HasRounds() && cg.matchStartTime != -1 && cg.time - rb.startTime > RB_JOIN_TIME);
    }
}

// Base game servers only tell these things with a sentence that starts with the name
void CG_RoundBarPrint(const char *text)
{
    static const struct {
        const char *text;
        int         team;
    } moves[] = {
        {" has joined the Allies", TEAM_ALLIES},
        {" has joined the Axis",   TEAM_AXIS  },
        {" has left the battle",   TEAM_NONE  },
    };
    size_t i;

    if (text[0] == 4) {
        CG_TopBarDeathText(RB_FindSubject(text + 1, qfalse), text + 1);
        RB_PlayerDied(RB_FindSubject(text + 1, qtrue));
        return;
    }

    if (text[0] == 2) {
        // Chat
        return;
    }
    if (text[0] > 0 && text[0] < ' ') {
        text++;
    }

    for (i = 0; i < ARRAY_LEN(moves); i++) {
        const int clientNum = RB_FindSubject(text, qfalse);

        if (clientNum != -1
            && !strncmp(text + strlen(cg.clientinfo[clientNum].name), moves[i].text, strlen(moves[i].text))) {
            RB_PlayerMoved(clientNum, moves[i].team);
            return;
        }
    }
}

void RB_ScoresReceived(const int teamScore[2], const int team[MAX_CLIENTS], const qboolean dead[MAX_CLIENTS])
{
    rb.teamScore[0] = teamScore[0];
    rb.teamScore[1] = teamScore[1];
    rb.scoresKnown  = qtrue;
    rb.answeredTime = cg.scoresRequestTime;
    memcpy(rb.team, team, sizeof(rb.team));
    memcpy(rb.dead, dead, sizeof(rb.dead));
}

static void RB_Update(void)
{
    const int own = cg.snap->ps.stats[STAT_TEAM];
    int       i;

    if (cg.matchStartTime == -1) {
        rb.startTime = cg.time;
        rb.waiting   = qtrue;
    } else if (rb.waiting) {
        // The first round starts without a restart of the map
        CG_RoundBarNewRound();
        rb.waiting = qfalse;
    }

    for (i = 0; i < MAX_CLIENTS; i++) {
        const int team = RB_TeamOf(i);

        if (rb.listedTeam[i] != team) {
            rb.listedTeam[i] = team;
            rb.team[i]       = team;
            rb.dead[i]       = qfalse;
            rb.eventTime     = cg.time;
        }
    }

    // The own wins, and the best ones, are in every snapshot
    if (rb.scoresKnown && RB_HasRounds() && (own == TEAM_ALLIES || own == TEAM_AXIS)) {
        const int wins = cg.snap->ps.stats[STAT_KILLS];
        const int best = cg.snap->ps.stats[STAT_HIGHEST_SCORE];

        rb.teamScore[own - TEAM_ALLIES] = wins;
        if (best > wins) {
            rb.teamScore[own == TEAM_ALLIES ? 1 : 0] = best;
        }
    }

    // Kept until the next restart, as the wins go up before this round leaves the screen
    if (!rb.round && rb.scoresKnown) {
        rb.round = rb.teamScore[0] + rb.teamScore[1] + 1;
    }

    CG_UpdateScores();
}

// Asks for the scores when something changed and the server allows it
void CG_UpdateScores(void)
{
    int interval;

    if (RB_ServerDropsCommands()) {
        if (RB_IsPlaying() || !RB_NeedsScores()) {
            return;
        }
        interval = 3000;
    } else {
        interval = RB_NeedsScores() ? 1500 : RB_HasRounds() ? 6000 : 2000;
    }

    if (cg.time < rb.requestTime) {
        rb.requestTime = cg.time;
    }
    if (cg.time - rb.requestTime < interval || cg.time - cg.scoresRequestTime < 1500) {
        return;
    }

    rb.requestTime       = cg.time;
    cg.scoresRequestTime = cg.time;
    cgi.SendClientCommand("score");
}

static void RB_DrawIcons(int team, float x, float y)
{
    const int side = team - TEAM_ALLIES;
    int       total, rows, columns, i, count = 0;
    float     pitch, size;

    for (i = 0, total = 0; i < MAX_CLIENTS; i++) {
        total += rb.team[i] == team;
    }
    if (!total) {
        return;
    }

    rows    = total > 14 ? 2 : 1;
    columns = (total + rows - 1) / rows;
    pitch   = Q_min(27.0f, RB_ICONS_WIDTH / columns);
    size    = Q_min(rows > 1 ? 14.0f : 25.0f, pitch * 1.05f);
    x += (RB_ICONS_WIDTH - pitch * columns) * 0.5f;

    for (i = 0; i < MAX_CLIENTS; i++) {
        if (rb.team[i] == team) {
            const float iconX = x + pitch * (count % columns + 0.5f);
            const float iconY = rows > 1 ? y - 7.0f + 14.0f * (count / columns) : y;

            SB_PlayerIcon(team, rb.dead[i], iconX, iconY, size, rb.dead[i] ? rbDead[side] : rbAlive[side]);
            count++;
        }
    }
}

// Number and word pairs, the numbers stand out
static void RB_DrawCounts(int team, float centerX, float y)
{
    const qboolean showAlive = (qboolean)(rb.scoresKnown && (RB_HasRounds() || !RB_ServerDropsCommands()));
    const char    *texts[4];
    char           numbers[2][8];
    int            alive = 0, dead = 0;
    int            i, count;
    float          width = 0;

    for (i = 0; i < MAX_CLIENTS; i++) {
        if (rb.team[i] == team) {
            if (rb.dead[i]) {
                dead++;
            } else {
                alive++;
            }
        }
    }

    Com_sprintf(numbers[0], sizeof(numbers[0]), "%i", showAlive ? alive : alive + dead);
    Com_sprintf(numbers[1], sizeof(numbers[1]), "%i", dead);
    texts[0] = numbers[0];
    texts[1] = showAlive ? (alive == 1 ? "Vivo" : "Vivos") : (alive + dead == 1 ? "Jugador" : "Jugadores");
    texts[2] = numbers[1];
    texts[3] = dead == 1 ? "Muerto" : "Muertos";
    count    = showAlive ? 4 : 2;

    for (i = 0; i < count; i++) {
        width += SB_TextWidth(i & 1 ? &sbText : &sbTitle, texts[i], i & 1 ? 15.5f : 18.0f) + (i == 1 ? 16.0f : 4.0f);
    }

    centerX -= width * 0.5f;
    for (i = 0; i < count; i++) {
        const sbFont_t *font   = i & 1 ? &sbText : &sbTitle;
        const float     pixels = i & 1 ? 15.5f : 18.0f;

        SB_Text(font, texts[i], centerX, y, pixels, SB_LEFT, i & 1 ? rbGray : rbWhite);
        centerX += SB_TextWidth(font, texts[i], pixels) + (i == 1 ? 16.0f : 4.0f);
    }
}

static void RB_DrawSide(int team, float center)
{
    const qboolean allies = (qboolean)(team == TEAM_ALLIES);
    const float    dir    = allies ? 1.0f : -1.0f;
    const float    edge   = center - dir * RB_HALF_WIDTH;
    const float    icons  = edge + dir * (RB_ICONS_X + RB_ICONS_WIDTH * 0.5f);
    const char    *score  = rb.scoresKnown ? va("%i", rb.teamScore[team - TEAM_ALLIES]) : "-";

    SB_Pic(
        allies ? SB_ART "barra-aliados" : SB_ART "barra-eje",
        allies ? edge : edge - RB_SIDE_WIDTH,
        RB_TOP,
        RB_SIDE_WIDTH,
        RB_HEIGHT,
        rbWhite
    );
    SB_Icon(
        allies ? SB_ART "insignia-aliados" : SB_ART "insignia-eje",
        edge + dir * 48.0f,
        RB_TOP + RB_HEIGHT * 0.5f,
        46.0f,
        rbWhite
    );
    RB_DrawIcons(team, icons - RB_ICONS_WIDTH * 0.5f, RB_TOP + 22.0f);
    RB_DrawCounts(team, icons + dir * 6.0f, RB_TOP + 48.0f);
    SB_Text(&sbTitle, score, edge + dir * RB_SCORE_X, RB_TOP + 30.0f, 42.0f, SB_CENTER, rbWhite);
}

void CG_DrawRoundBar(void)
{
    const char *label;
    float       center;
    int         seconds;

    if (!cg.snap || !CG_RoundBarEnabled()) {
        return;
    }

    RB_Update();
    if (CG_SpectatorHudShown()) {
        // cg_spectator.cpp has its own
        return;
    }
    SB_BeginDraw();
    center = cgs.glconfig.vidWidth / sbScale * 0.5f;
    if (!cgi.HUD_Begin(
            HUD_TOPBAR,
            (center - RB_HALF_WIDTH) * sbScale,
            RB_TOP * sbScale,
            RB_HALF_WIDTH * 2.0f * sbScale,
            RB_HEIGHT * sbScale
        )) {
        return;
    }

    SB_Pic(SB_ART "barra-centro", center - 75.0f, RB_TOP, 150.0f, RB_HEIGHT, rbWhite);
    RB_DrawSide(TEAM_ALLIES, center);
    RB_DrawSide(TEAM_AXIS, center);

    if (cg.matchStartTime == -1) {
        SB_Text(&sbText, "Esperando", center, RB_TOP + 21.0f, 17.0f, SB_CENTER, rbWhite);
        SB_Text(&sbText, "jugadores", center, RB_TOP + 41.0f, 17.0f, SB_CENTER, rbWhite);
    } else {
        label = !RB_HasRounds() ? (cgs.fraglimit ? va("A %i bajas", cgs.fraglimit) : "Por equipos")
                : !rb.round     ? "Ronda"
                : cgs.fraglimit ? va("Ronda %i \xB7 a %i", rb.round, cgs.fraglimit)
                                : va("Ronda %i", rb.round);
        if (cgs.matchEndTime) {
            seconds = Q_max(0, (cgs.matchEndTime - cg.time) / 1000);
            SB_Text(
                &sbTitle,
                va("%02i:%02i", seconds / 60, seconds % 60),
                center,
                RB_TOP + 21.0f,
                31.0f,
                SB_CENTER,
                rbWhite
            );
            SB_Text(&sbText, label, center, RB_TOP + 47.0f, RB_HasRounds() && cgs.fraglimit ? 14.0f : 17.0f, SB_CENTER, rbGray);
        } else {
            SB_Text(&sbText, label, center, RB_TOP + 31.0f, RB_HasRounds() && cgs.fraglimit ? 14.0f : 18.0f, SB_CENTER, rbWhite);
        }
    }

    cgi.HUD_End();
}

int RB_TeamScore(int side)
{
    return rb.scoresKnown ? rb.teamScore[side] : -1;
}

int CG_RoundBarTeam(int clientNum)
{
    return rb.team[clientNum];
}

qboolean CG_RoundBarDead(int clientNum)
{
    return rb.dead[clientNum];
}

void CG_DrawTopLayer(void)
{
    CG_UpdateScoreHuds(qfalse);
    if (CG_EndScreenShown()) {
        CG_DrawEndScreen();
        return;
    }
    CG_DrawRoundBar();
    CG_DrawTopBar();
    CG_DrawSpectatorHud();
    CG_DrawKillFeed();
    CG_DrawModernScoreboard();
}
