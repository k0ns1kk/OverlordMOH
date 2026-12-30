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
// Modern scoreboard, drawn by cgame instead of the menu-based list

#include "cg_local.h"

#define SB_MAX_ROWS     MAX_CLIENTS
#define SB_WIDTH        540.0f
#define SB_TOP          98.0f // below the compass and the chat
#define SB_MARGIN       10.0f
#define SB_TEAM_WIDTH   82.0f
#define SB_HEADER       34.0f
#define SB_COLUMNS      14.0f
#define SB_OBJECTIVE    15.0f
#define SB_GAP          8.0f
#define SB_FOOTER       18.0f
#define SB_ROW_MAX      15.0f
#define SB_ROW_MIN      6.5f
#define SB_TEAM_MIN     62.0f
#define SB_COL_TIME     120.0f
#define SB_COL_KILLS    64.0f
#define SB_COL_TOTAL    14.0f

typedef struct {
    int      clientNum;
    int      team;
    qboolean dead;
    int      kills;
    int      total;
    char     time[16];
    char     ping[8];
} sbRow_t;

typedef struct {
    sbRow_t rows[SB_MAX_ROWS];
    int     numRows;
    int     teamScore[2];
    qboolean received;
} sbData_t;

static sbData_t sb;
static cvar_t  *cg_modernScoreboard;

// All coordinates below are in a 480 units high screen
static float sbScale;

static const vec4_t sbWhite      = {0.94f, 0.94f, 0.92f, 1.0f};
static const vec4_t sbGray       = {0.62f, 0.64f, 0.66f, 1.0f};
static const vec4_t sbDead       = {0.46f, 0.47f, 0.49f, 1.0f};
static const vec4_t sbPanel      = {0.09f, 0.10f, 0.11f, 0.90f};
static const vec4_t sbAllies     = {0.22f, 0.27f, 0.33f, 0.75f};
static const vec4_t sbAxis       = {0.33f, 0.24f, 0.22f, 0.75f};
static const vec4_t sbNeutral    = {0.24f, 0.26f, 0.28f, 0.75f};
static const vec4_t sbOwn        = {0.76f, 0.47f, 0.19f, 0.95f};
static const vec4_t sbDim        = {0.09f, 0.10f, 0.11f, 0.62f};

static void SB_Box(float x, float y, float w, float h, const vec4_t color)
{
    cgi.R_SetColor(color);
    cgi.R_DrawBox(x * sbScale, y * sbScale, w * sbScale, h * sbScale);
}

static void SB_Pic(float x, float y, float size, const char *shader, float alpha)
{
    vec4_t color = {1.0f, 1.0f, 1.0f, alpha};

    cgi.R_SetColor(color);
    cgi.R_DrawStretchPic(
        x * sbScale, y * sbScale, size * sbScale, size * sbScale, 0, 0, 1, 1, cgi.R_RegisterShader(shader)
    );
}

static float SB_TextWidth(fontheader_t *font, const char *text, float size)
{
    return cgi.UI_FontStringWidth(font, text, -1) * size;
}

// align: 0 = left, 1 = center, 2 = right
static void SB_Text(fontheader_t *font, const char *text, float x, float y, float size, int align, const vec4_t color)
{
    vec2_t virtualScale;

    if (!font || !text[0]) {
        return;
    }

    if (align) {
        x -= SB_TextWidth(font, text, size) * (align == 1 ? 0.5f : 1.0f);
    }

    virtualScale[0] = virtualScale[1] = size * sbScale;
    cgi.R_SetColor(color);
    cgi.R_DrawString(font, text, x / size, y / size, -1, virtualScale);
}

// Shortens the text until it fits, so that long names never run into the columns
static void SB_TextFit(
    fontheader_t *font, const char *text, float x, float y, float size, float maxWidth, const vec4_t color
)
{
    char   buffer[256];
    size_t len;

    Q_strncpyz(buffer, text, sizeof(buffer));
    len = strlen(buffer);
    while (len > 0 && SB_TextWidth(font, buffer, size) > maxWidth) {
        buffer[--len] = 0;
    }

    SB_Text(font, buffer, x, y, size, 0, color);
}

qboolean CG_UseModernScoreboard(void)
{
    if (!cg_modernScoreboard) {
        cg_modernScoreboard = cgi.Cvar_Get("cg_modernScoreboard", "1", CVAR_ARCHIVE);
    }

    // The expansion modes have extra objective widgets, keep their own menu
    return (qboolean)(cg_modernScoreboard->integer && cgs.gametype >= GT_FFA && cgs.gametype <= GT_OBJECTIVE);
}

void CG_ResetModernScores(void)
{
    memset(&sb, 0, sizeof(sb));
}

void CG_ParseModernScores(void)
{
    const qboolean teams = (qboolean)(cgs.gametype > GT_FFA);
    int            count;
    int            arg;
    int            i;

    if (!CG_UseModernScoreboard()) {
        return;
    }

    CG_ResetModernScores();
    sb.received = qtrue;

    count = atoi(cgi.Argv(1));
    arg   = 2;

    for (i = 0; i < count && arg < cgi.Argc(); i++) {
        const int clientNum = atoi(cgi.Argv(arg));
        sbRow_t  *row;
        int       team = 0;

        if (teams) {
            team = atoi(cgi.Argv(arg + 1));
        }

        if (clientNum < 0) {
            if (teams && clientNum == -1 && (team == TEAM_ALLIES || team == TEAM_AXIS)) {
                int scoreArg;

                if (cg_protocol >= PROTOCOL_MOHTA_MIN) {
                    // the number of players comes before the score
                    scoreArg = arg + 3;
                    arg++;
                } else {
                    // round based: wins in a row, then wins
                    scoreArg = arg + (cgs.gametype >= GT_TEAM_ROUNDS ? 3 : 2);
                }
                sb.teamScore[team - TEAM_ALLIES] = atoi(cgi.Argv(scoreArg));
            }
            arg += teams ? 6 : 5;
            continue;
        }

        if (clientNum < MAX_CLIENTS && sb.numRows < SB_MAX_ROWS) {
            const int first = arg + (teams ? 2 : 1);

            row            = &sb.rows[sb.numRows++];
            row->clientNum = clientNum;
            row->team      = abs(team);
            row->dead      = (qboolean)(team < 0);
            row->kills     = atoi(cgi.Argv(first));
            row->total     = atoi(cgi.Argv(first + 1));
            Q_strncpyz(row->time, cgi.Argv(first + 2), sizeof(row->time));
            Q_strncpyz(row->ping, cgi.Argv(first + 3), sizeof(row->ping));
        }
        arg += teams ? 6 : 5;
    }
}

static const char *SB_MapName(void)
{
    static const char *names[][2] = {
        {"obj/obj_team1", "The Hunt"          },
        {"obj/obj_team2", "V2 Rocket Facility"},
        {"obj/obj_team3", "Omaha Beach"       },
        {"obj/obj_team4", "The Bridge"        },
        {"dm/mohdm1",     "Southern France"   },
        {"dm/mohdm2",     "Destroyed Village" },
        {"dm/mohdm3",     "Remagen"           },
        {"dm/mohdm4",     "The Crossroads"    },
        {"dm/mohdm5",     "Snowy Park"        },
        {"dm/mohdm6",     "Stalingrad"        },
        {"dm/mohdm7",     "Algiers"           },
    };
    const char *map = Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "mapname");
    const char *slash;
    size_t      i;

    for (i = 0; i < ARRAY_LEN(names); i++) {
        if (!Q_stricmp(map, names[i][0])) {
            return names[i][1];
        }
    }

    slash = strrchr(map, '/');
    return slash ? slash + 1 : map;
}

static const char *SB_GameTypeName(void)
{
    switch (cgs.gametype) {
    case GT_FFA:
        return "Free-For-All";
    case GT_TEAM:
        return "Team Match";
    case GT_TEAM_ROUNDS:
        return "Round Based";
    default:
        return "Objective";
    }
}

static void SB_DrawRow(const sbRow_t *row, float x, float y, float w, float h, const vec4_t back)
{
    fontheader_t *font = cgi.R_LoadFont("verdana-14");
    const float   size = (h - 1.0f) / SB_ROW_MAX * 0.72f;
    const float   ty   = y + (h - 1.0f) * 0.5f - 8.0f * size;
    const float  *color;
    const qboolean own = (qboolean)(cg.snap && row->clientNum == cg.snap->ps.clientNum);

    color = row->dead ? sbDead : sbWhite;
    SB_Box(x, y, w, h - 1.0f, own ? sbOwn : back);
    if (own) {
        color = sbWhite;
    }

    SB_Text(font, row->ping, x + 24.0f, ty, size, 2, own ? sbWhite : sbGray);
    SB_TextFit(font, cg.clientinfo[row->clientNum].name, x + 34.0f, ty, size, w - 34.0f - SB_COL_TIME - 34.0f, color);
    SB_Text(font, row->time, x + w - SB_COL_TIME, ty, size, 2, color);
    SB_Text(font, va("%i", row->kills), x + w - SB_COL_KILLS, ty, size, 2, color);
    SB_Text(font, va("%i", row->total), x + w - SB_COL_TOTAL, ty, size, 2, color);
}

static void SB_CountTeam(int team, int *players, int *alive)
{
    int i;

    *players = *alive = 0;
    for (i = 0; i < sb.numRows; i++) {
        if (sb.rows[i].team == team) {
            (*players)++;
            if (!sb.rows[i].dead) {
                (*alive)++;
            }
        }
    }
}

static float SB_TeamHeight(int team, float rowHeight)
{
    int players, alive;

    SB_CountTeam(team, &players, &alive);
    return Q_max(SB_OBJECTIVE + players * rowHeight, SB_TEAM_MIN);
}

static void SB_DrawTeam(int team, float x, float y, float w, float rowHeight)
{
    const qboolean allies = (qboolean)(team == TEAM_ALLIES);
    fontheader_t  *title  = cgi.R_LoadFont("facfont-20");
    fontheader_t  *font   = cgi.R_LoadFont("verdana-14");
    const float    center = x + SB_TEAM_WIDTH * 0.5f - 4.0f;
    const float    left   = x + SB_TEAM_WIDTH;
    char           objective[256];
    int            players, alive;
    int            i;

    SB_CountTeam(team, &players, &alive);

    SB_Pic(center - 20.0f, y - 1.0f, 40.0f, allies ? "textures/hud/allies" : "textures/hud/axis", 1.0f);
    // The team shaders ignore the vertex color, dim them so that the score stands out
    SB_Box(center - 21.0f, y - 2.0f, 42.0f, 42.0f, sbDim);
    SB_Text(title, va("%i", sb.teamScore[team - TEAM_ALLIES]), center, y + 4.0f, 1.6f, 1, sbWhite);
    SB_Text(title, cgi.LV_ConvertString(allies ? "Allies" : "Axis"), center, y + 39.0f, 0.62f, 1, sbWhite);
    if (cgs.gametype >= GT_TEAM_ROUNDS) {
        SB_Text(font, va("Alive %i/%i", alive, players), center, y + 50.0f, 0.55f, 1, sbGray);
    }

    objective[0] = 0;
    if (cgs.gametype == GT_OBJECTIVE) {
        for (i = 1; i <= 3; i++) {
            const char *text =
                cgi.Cvar_Get(va("cg_obj_%stext%i", allies ? "allied" : "axis", i), "", 0)->string;

            while (*text == ' ' || *text == '-') {
                text++;
            }
            if (*text) {
                if (objective[0]) {
                    Q_strcat(objective, sizeof(objective), " ");
                }
                Q_strcat(objective, sizeof(objective), text);
            }
        }
    }
    SB_TextFit(
        font, objective[0] ? objective : va("%i players", players), left + 2.0f, y + 1.0f, 0.66f, w - SB_TEAM_WIDTH - 4.0f, sbWhite
    );

    y += SB_OBJECTIVE;
    for (i = 0; i < sb.numRows; i++) {
        if (sb.rows[i].team == team) {
            SB_DrawRow(&sb.rows[i], left, y, w - SB_TEAM_WIDTH, rowHeight, allies ? sbAllies : sbAxis);
            y += rowHeight;
        }
    }
}

static qboolean SB_IsSpectator(const sbRow_t *row)
{
    return (qboolean)(cgs.gametype > GT_FFA && row->team != TEAM_ALLIES && row->team != TEAM_AXIS);
}

void CG_DrawModernScoreboard(void)
{
    const qboolean teams = (qboolean)(cgs.gametype > GT_FFA);
    fontheader_t  *title;
    fontheader_t  *font;
    char           spectators[512];
    float          x, y, w, h, rowHeight, top, right;
    int            i, count;

    if (!cg.snap || !cg.showScores || !sb.received || !CG_UseModernScoreboard()) {
        return;
    }

    sbScale = cgs.glconfig.vidHeight / 480.0f;
    title   = cgi.R_LoadFont("facfont-20");
    font    = cgi.R_LoadFont("verdana-14");

    spectators[0] = 0;
    count         = 0;
    for (i = 0; i < sb.numRows; i++) {
        if (SB_IsSpectator(&sb.rows[i])) {
            if (spectators[0]) {
                Q_strcat(spectators, sizeof(spectators), "  -  ");
            }
            Q_strcat(spectators, sizeof(spectators), cg.clientinfo[sb.rows[i].clientNum].name);
        } else {
            count++;
        }
    }

    // Shrink the rows until everybody fits
    for (rowHeight = SB_ROW_MAX;; rowHeight -= 0.5f) {
        h = SB_HEADER + SB_COLUMNS + SB_MARGIN;
        if (teams) {
            h += SB_TeamHeight(TEAM_ALLIES, rowHeight) + SB_GAP + SB_TeamHeight(TEAM_AXIS, rowHeight);
        } else {
            h += count * rowHeight;
        }
        if (spectators[0]) {
            h += SB_FOOTER;
        }
        if (h <= 472.0f - SB_TOP || rowHeight <= SB_ROW_MIN) {
            break;
        }
    }

    w     = SB_WIDTH;
    x     = (cgs.glconfig.vidWidth / sbScale - w) * 0.5f;
    top   = Q_max(SB_TOP, (480.0f - h) * 0.5f);
    if (top + h > 476.0f) {
        top = Q_max(4.0f, 476.0f - h);
    }
    y     = top;
    right = x + w - SB_MARGIN;

    SB_Box(x, top, w, h, sbPanel);

    SB_Text(title, va("%s  |  %s", SB_GameTypeName(), SB_MapName()), x + SB_MARGIN, y + 5.0f, 0.85f, 0, sbWhite);
    SB_TextFit(
        font,
        Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "sv_hostname"),
        x + SB_MARGIN,
        y + 21.0f,
        0.6f,
        w - 2.0f * SB_MARGIN,
        sbGray
    );
    if (cg.matchStartTime != -1 && cgs.matchEndTime) {
        const int seconds = Q_max(0, (cgs.matchEndTime - cg.time) / 1000);

        SB_Text(title, va("%i:%02i", seconds / 60, seconds % 60), right, y + 5.0f, 0.85f, 2, sbWhite);
    }
    y += SB_HEADER;

    SB_Text(font, "Ping", x + SB_MARGIN + (teams ? SB_TEAM_WIDTH : 0.0f) + 24.0f, y, 0.6f, 2, sbGray);
    SB_Text(font, cgi.LV_ConvertString("Time"), right - SB_COL_TIME, y, 0.6f, 2, sbGray);
    SB_Text(font, cgi.LV_ConvertString("Kills"), right - SB_COL_KILLS, y, 0.6f, 2, sbGray);
    SB_Text(
        font, cgi.LV_ConvertString(cgs.gametype > GT_TEAM ? "Total" : "Deaths"), right - SB_COL_TOTAL + 6.0f, y, 0.6f, 2, sbGray
    );
    y += SB_COLUMNS;

    if (teams) {
        SB_DrawTeam(TEAM_ALLIES, x + SB_MARGIN, y, w - 2.0f * SB_MARGIN, rowHeight);
        y += SB_TeamHeight(TEAM_ALLIES, rowHeight) + SB_GAP;
        SB_DrawTeam(TEAM_AXIS, x + SB_MARGIN, y, w - 2.0f * SB_MARGIN, rowHeight);
        y += SB_TeamHeight(TEAM_AXIS, rowHeight);
    } else {
        for (i = 0; i < sb.numRows; i++) {
            SB_DrawRow(&sb.rows[i], x + SB_MARGIN, y, w - 2.0f * SB_MARGIN, rowHeight, sbNeutral);
            y += rowHeight;
        }
    }

    if (spectators[0]) {
        const char *label = cgi.LV_ConvertString("Spectators");

        SB_Text(font, label, x + SB_MARGIN, y + 6.0f, 0.6f, 0, sbGray);
        SB_TextFit(
            font,
            spectators,
            x + SB_MARGIN + SB_TEAM_WIDTH,
            y + 6.0f,
            0.6f,
            w - 2.0f * SB_MARGIN - SB_TEAM_WIDTH,
            sbWhite
        );
    }

    cgi.R_SetColor(NULL);
}
