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
// Modern scoreboard, drawn by cgame instead of the menu-based list.
// Its images and fonts are built into the program, see qcommon/ui_assets.c

#include "cg_modern_ui.h"

#define SB_TOP           79.0f
#define SB_HEADER        102.0f
#define SB_PADDING       20.0f
#define SB_CARD_WIDTH    243.0f
#define SB_TEAM_X        284.0f
#define SB_TEAM_WIDTH    1058.0f
#define SB_TEAM_HEADER   50.0f
#define SB_TEAM_GAP      25.0f
#define SB_FOOTER        34.0f
#define SB_ROW_MAX       31.4f
#define SB_ROW_MIN       12.0f
#define SB_BODY_MIN      530.0f

// Columns, from the left side of the team table
#define SB_COL_ARROW 27.0f
#define SB_COL_ICON  74.0f
#define SB_COL_NAME  114.0f
#define SB_COL_KILLS 690.0f
#define SB_COL_TOTAL 826.0f
#define SB_COL_PING  966.0f


static sbData_t sb;
static cvar_t  *cg_modernScoreboard;
static cvar_t  *cg_scoreboardAlpha;
static vec4_t   sbPanel; // backgrounds, see through
static vec4_t   sbInner; // backgrounds over the panel
float           sbScale;

extern const sbFont_t sbText  = {"ovl-texto", 10.5f, 14.0f};
extern const sbFont_t sbTitle = {"ovl-titulo", 14.5f, 19.0f};

static const vec4_t sbWhite  = {0.94f, 0.94f, 0.91f, 1.0f};
static const vec4_t sbCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t sbGray   = {0.72f, 0.70f, 0.66f, 1.0f};
static const vec4_t sbDead   = {0.56f, 0.47f, 0.45f, 1.0f};
static const vec4_t sbAlliesIcon = {0.62f, 0.82f, 1.0f, 1.0f};
static const vec4_t sbAxisIcon = {1.0f, 0.60f, 0.56f, 1.0f};
static const vec4_t sbFreeIcon = {0.93f, 0.79f, 0.50f, 1.0f};
static const vec4_t sbGold   = {0.98f, 0.80f, 0.30f, 1.0f};
static const vec4_t sbShade  = {0.0f, 0.0f, 0.0f, 0.50f};
static const vec4_t sbOwnDead = {0.62f, 0.55f, 0.50f, 0.60f};
static const vec4_t sbLine   = {0.50f, 0.45f, 0.36f, 0.55f};
static const vec4_t sbOpaque = {1.0f, 1.0f, 1.0f, 1.0f};
static const vec4_t sbChosen = {0.98f, 0.80f, 0.30f, 0.17f};
static const vec4_t sbOver   = {1.0f, 1.0f, 1.0f, 0.10f};
static const vec4_t sbSepia  = {0.36f, 0.24f, 0.10f, 0.32f};

// While it is pinned the mouse chooses a player
static qboolean sbPinned;
static float    sbMouse[2]; // pixels
static int      sbHover    = -1;
static int      sbSelected = -1;

typedef struct {
    const char *header;
    const char *badge;
    const char *watermark;
    vec4_t      fill;
    vec4_t      stripe;
    vec4_t      line;
} sbStyle_t;

static const sbStyle_t sbStyles[3] = {
    {SB_ART "aliados",
     SB_ART "insignia-aliados",
     SB_ART "marca-aliados",
     {0.035f, 0.060f, 0.090f, 0.96f},
     {0.35f, 0.55f, 0.75f, 0.10f},
     {0.28f, 0.42f, 0.56f, 0.75f}},
    {SB_ART "eje",
     SB_ART "insignia-eje",
     SB_ART "marca-eje",
     {0.085f, 0.045f, 0.045f, 0.96f},
     {0.75f, 0.45f, 0.40f, 0.09f},
     {0.50f, 0.29f, 0.27f, 0.75f}},
    {SB_ART "todos",
     SB_ART "mira",
     SB_ART "laurel",
     {0.075f, 0.062f, 0.038f, 0.96f},
     {0.75f, 0.62f, 0.38f, 0.09f},
     {0.50f, 0.41f, 0.24f, 0.75f}},
};

static void SB_Box(float x, float y, float w, float h, const vec4_t color)
{
    cgi.R_SetColor(color);
    cgi.R_DrawBox(x * sbScale, y * sbScale, w * sbScale, h * sbScale);
}

void SB_Part(float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t shader)
{
    cgi.R_DrawStretchPic(x * sbScale, y * sbScale, w * sbScale, h * sbScale, s1, t1, s2, t2, shader);
}

void SB_Pic(const char *name, float x, float y, float w, float h, const vec4_t color)
{
    const qhandle_t shader = cgi.R_RegisterShaderNoMip(name);

    if (shader) {
        cgi.R_SetColor(color);
        SB_Part(x, y, w, h, 0, 0, 1, 1, shader);
    }
}

int SB_PlayerKills(int client)
{
    int i;

    for (i = 0; i < sb.numRows; i++) {
        if (sb.rows[i].clientNum == client) {
            return sb.rows[i].kills;
        }
    }

    return 0;
}

// Square image from its center
void SB_Icon(const char *name, float x, float y, float size, const vec4_t color)
{
    SB_Pic(name, x - size * 0.5f, y - size * 0.5f, size, size, color);
}

// Frame whose corners keep their size
void SB_Frame(const char *name, float x, float y, float w, float h, float corner, const vec4_t color)
{
    const qhandle_t shader = cgi.R_RegisterShaderNoMip(name);
    const float     px[4]  = {x, x + corner, x + w - corner, x + w};
    const float     py[4]  = {y, y + corner, y + h - corner, y + h};
    const float     tex[4] = {0.0f, 0.375f, 0.625f, 1.0f};
    int             i, j;

    if (!shader) {
        return;
    }

    cgi.R_SetColor(color);
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            SB_Part(
                px[i], py[j], px[i + 1] - px[i], py[j + 1] - py[j], tex[i], tex[j], tex[i + 1], tex[j + 1], shader
            );
        }
    }
}

float SB_TextWidth(const sbFont_t *font, const char *text, float pixels)
{
    return cgi.UI_FontStringWidth(cgi.R_LoadFont(font->name), text, -1) * pixels / font->unitsPerPixel;
}

// y is the middle of the line
void
SB_Text(const sbFont_t *font, const char *text, float x, float y, float pixels, sbAlign_t align, const vec4_t color)
{
    fontheader_t *header = cgi.R_LoadFont(font->name);
    const float   size   = pixels / font->unitsPerPixel;
    vec2_t        virtualScale;

    if (!header || !text[0]) {
        return;
    }

    if (align == SB_CENTER) {
        x -= SB_TextWidth(font, text, pixels) * 0.5f;
    }

    virtualScale[0] = virtualScale[1] = size * sbScale;
    cgi.R_SetColor(color);
    cgi.R_DrawString(header, text, x / size, y / size - font->height * 0.5f, -1, virtualScale);
}

// Shortens the text until it fits, so that long names never run into the columns
void SB_TextFit(
    const sbFont_t *font, const char *text, float x, float y, float pixels, float maxWidth, const vec4_t color
)
{
    char   buffer[256];
    size_t len;

    Q_strncpyz(buffer, text, sizeof(buffer));
    len = strlen(buffer);
    while (len > 0 && SB_TextWidth(font, buffer, pixels) > maxWidth) {
        buffer[--len] = 0;
    }

    SB_Text(font, buffer, x, y, pixels, SB_LEFT, color);
}

// Splits the text in lines by its spaces, returns the position after the last one
static float SB_TextWrap(const char *text, float x, float y, float pixels, float maxWidth, float lineHeight)
{
    char line[256];

    line[0] = 0;
    while (*text) {
        char   word[128];
        char   test[256];
        size_t len = 0;

        while (*text == ' ') {
            text++;
        }
        while (*text && *text != ' ') {
            if (len < sizeof(word) - 1) {
                word[len++] = *text;
            }
            text++;
        }
        word[len] = 0;

        Com_sprintf(test, sizeof(test), "%s%s%s", line, line[0] ? " " : "", word);
        if (line[0] && SB_TextWidth(&sbText, test, pixels) > maxWidth) {
            SB_Text(&sbText, line, x, y, pixels, SB_LEFT, sbWhite);
            y += lineHeight;
            Q_strncpyz(line, word, sizeof(line));
        } else {
            Q_strncpyz(line, test, sizeof(line));
        }
    }

    if (line[0]) {
        SB_Text(&sbText, line, x, y, pixels, SB_LEFT, sbWhite);
        y += lineHeight;
    }

    return y;
}

qboolean CG_UseModernScoreboard(void)
{
    if (!cg_modernScoreboard) {
        cg_modernScoreboard = cgi.Cvar_Get("cg_modernScoreboard", "1", CVAR_ARCHIVE);
    }

    // The expansion modes have extra objective widgets, keep their own menu
    return (qboolean)(cg_modernScoreboard->integer && cgs.gametype >= GT_FFA && cgs.gametype <= GT_OBJECTIVE);
}

qboolean CG_ScoresPinned(void)
{
    if (sbPinned && (!cg.snap || !cg.showScores || !CG_UseModernScoreboard() || CG_EndScreenShown())) {
        sbPinned = qfalse;
    }
    return sbPinned;
}

void CG_ScoresMouse(float x, float y)
{
    sbMouse[0] = x;
    sbMouse[1] = y;
}

static const sbRow_t *SB_FindRow(int client)
{
    int i;

    for (i = 0; i < sb.numRows; i++) {
        if (sb.rows[i].clientNum == client) {
            return &sb.rows[i];
        }
    }
    return NULL;
}

qboolean CG_ScoresKey(int button)
{
    if (!CG_ScoresPinned()) {
        if (button != 2 || !cg.snap || !cg.showScores || !sb.received || !CG_UseModernScoreboard() || CG_EndScreenShown()) {
            return qfalse;
        }
        sbPinned   = qtrue;
        sbHover    = -1;
        sbSelected = cg.snap->ps.clientNum;
        return qtrue;
    }

    if (button == 1) {
        if (sbHover != -1) {
            sbSelected = sbHover;
        }
        return qtrue;
    }

    sbPinned = qfalse;
    CG_EndScreenTable(qfalse);
    cg.showScores = qfalse;
    cgi.UI_HideScoreBoard();
    return qtrue;
}

const sbData_t *SB_Data(void)
{
    return &sb;
}

void SB_BeginDraw(void)
{
    sbScale = Q_min(cgs.glconfig.vidHeight / SB_SCREEN_HEIGHT, cgs.glconfig.vidWidth / (SB_WIDTH + 24.0f));
}

void CG_ResetModernScores(void)
{
    memset(&sb, 0, sizeof(sb));
}

void CG_ParseModernScores(void)
{
    const qboolean teams = (qboolean)(cgs.gametype > GT_FFA);
    qboolean       dead[MAX_CLIENTS];
    int            playerTeam[MAX_CLIENTS];
    int            count;
    int            arg;
    int            i;

    if (!CG_UseModernScoreboard()) {
        return;
    }

    CG_ResetModernScores();
    sb.received = qtrue;
    memset(dead, 0, sizeof(dead));
    memset(playerTeam, 0, sizeof(playerTeam));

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

        if (clientNum < MAX_CLIENTS && sb.numRows < MAX_CLIENTS) {
            const int first = arg + (teams ? 2 : 1);

            row            = &sb.rows[sb.numRows++];
            row->clientNum = clientNum;
            row->team      = abs(team);
            row->dead      = (qboolean)(team < 0);
            dead[clientNum] = row->dead;
            if (row->team == TEAM_ALLIES || row->team == TEAM_AXIS) {
                playerTeam[clientNum] = row->team;
            }
            row->kills     = atoi(cgi.Argv(first));
            row->total     = atoi(cgi.Argv(first + 1));
            Q_strncpyz(row->time, cgi.Argv(first + 2), sizeof(row->time));
            Q_strncpyz(row->ping, cgi.Argv(first + 3), sizeof(row->ping));
        }
        arg += teams ? 6 : 5;
    }

    RB_ScoresReceived(sb.teamScore, playerTeam, dead);

    if (!teams) {
        int clients[MAX_CLIENTS], kills[MAX_CLIENTS];

        for (i = 0; i < sb.numRows; i++) {
            clients[i] = sb.rows[i].clientNum;
            kills[i]   = sb.rows[i].kills;
        }
        TB_ScoresReceived(clients, kills, sb.numRows);
    }
}

const char *SB_MapName(void)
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

static qboolean SB_IsSpectator(const sbRow_t *row)
{
    return (qboolean)(cgs.gametype > GT_FFA && row->team != TEAM_ALLIES && row->team != TEAM_AXIS);
}

// team 0 is everybody in a free-for-all match
static qboolean SB_InTeam(const sbRow_t *row, int team)
{
    return (qboolean)(!team || row->team == team);
}

static void SB_CountTeam(int team, int *players, int *alive)
{
    int i;

    *players = *alive = 0;
    for (i = 0; i < sb.numRows; i++) {
        if (SB_InTeam(&sb.rows[i], team)) {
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
    // An empty team still shows some of its table
    return SB_TEAM_HEADER + Q_max(players, 1) * rowHeight;
}

static void SB_DrawPing(const char *ping, float x, float y, float size, qboolean dead)
{
    static const vec4_t good = {0.36f, 0.83f, 0.09f, 1.0f};
    static const vec4_t fair = {0.92f, 0.78f, 0.15f, 1.0f};
    static const vec4_t bad  = {0.88f, 0.25f, 0.15f, 1.0f};
    static const vec4_t off  = {1.0f, 1.0f, 1.0f, 0.14f};
    const int           value = atoi(ping); // "bot" is 0
    const int           bars  = value < 80 ? 4 : value < 140 ? 3 : value < 220 ? 2 : 1;
    const float        *color = bars >= 3 ? good : bars == 2 ? fair : bad;
    int                 i;

    for (i = 0; i < 4; i++) {
        const float h = (5.0f + i * 4.0f) * size;

        SB_Box(x + (i * 5.2f - 10.0f) * size, y + 8.5f * size - h, 4.0f * size, h, i < bars ? (dead ? sbDead : color) : off);
    }
}

// Helmet of the side, crossed out when dead
void SB_PlayerIcon(int team, qboolean dead, float x, float y, float size, const float *color)
{
    static const vec4_t cross = {0.96f, 0.95f, 0.92f, 1.0f};

    SB_Icon(team == TEAM_AXIS ? SB_ART "casco-eje" : SB_ART "casco-aliado", x, y, size, color);
    if (dead) {
        SB_Icon(SB_ART "tachado", x, y, size * 0.76f, cross);
    }
}

void SB_PlayerFace(int client, int team, qboolean dead, float x, float y, float helmet, float picture, const float *color)
{
    static const vec4_t alive  = {1.0f, 1.0f, 1.0f, 1.0f};
    static const vec4_t fallen = {0.45f, 0.45f, 0.45f, 0.85f};
    static const vec4_t cross  = {0.96f, 0.95f, 0.92f, 1.0f};
    const qhandle_t     shader = cgi.PlayerPicture(client);

    if (!shader) {
        SB_PlayerIcon(team, dead, x, y, helmet, color);
        return;
    }
    cgi.R_SetColor(dead ? fallen : alive);
    SB_Part(x - picture * 0.5f, y - picture * 0.5f, picture, picture, 0.0f, 0.0f, 1.0f, 1.0f, shader);
    if (dead) {
        SB_Icon(SB_ART "tachado", x, y, picture * 0.7f, cross);
    }
}

static void SB_DrawRow(const sbRow_t *row, int team, float x, float y, float h)
{
    const qboolean own    = (qboolean)(cg.snap && row->clientNum == cg.snap->ps.clientNum);
    const float   *color  = row->dead ? sbDead : sbWhite;
    const float    size   = h / SB_ROW_MAX;
    const float    pixels = 21.0f * size;
    const float    middle = y + h * 0.5f;
    const float    mouse[2] = {sbMouse[0] / sbScale - x, sbMouse[1] / sbScale - y};

    if (sbPinned && mouse[0] >= 0.0f && mouse[0] < SB_TEAM_WIDTH && mouse[1] >= 0.0f && mouse[1] < h) {
        sbHover = row->clientNum;
    }

    if (row->dead) {
        SB_Box(x + 2.0f, y + 1.0f, SB_TEAM_WIDTH - 4.0f, h - 1.0f, sbShade);
    }

    if (own) {
        SB_Pic(SB_ART "propia", x, y, SB_TEAM_WIDTH, h, row->dead ? sbOwnDead : sbOpaque);
        SB_Icon(SB_ART "flecha", x + SB_COL_ARROW, middle, 25.0f * size, sbOpaque);
        if (row->dead) {
            color = sbGray;
        }
    }

    if (sbPinned && row->clientNum == sbSelected) {
        SB_Box(x + 2.0f, y + 1.0f, SB_TEAM_WIDTH - 4.0f, h - 1.0f, sbChosen);
        SB_Box(x + 2.0f, y + 1.0f, 4.0f, h - 1.0f, sbGold);
    } else if (sbPinned && row->clientNum == sbHover) {
        SB_Box(x + 2.0f, y + 1.0f, SB_TEAM_WIDTH - 4.0f, h - 1.0f, sbOver);
    }

    SB_PlayerFace(
        row->clientNum, team, row->dead, x + SB_COL_ICON, middle, 30.0f * size, 34.0f * size, row->dead ? sbDead : team == TEAM_AXIS ? sbAxisIcon : team == TEAM_ALLIES ? sbAlliesIcon : sbFreeIcon
    );
    SB_TextFit(
        &sbText,
        cg.clientinfo[row->clientNum].name,
        x + SB_COL_NAME,
        middle,
        pixels,
        SB_COL_KILLS - SB_COL_NAME - 40.0f,
        color
    );
    SB_Text(&sbText, va("%i", row->kills), x + SB_COL_KILLS, middle, pixels, SB_CENTER, color);
    SB_Text(&sbText, va("%i", row->total), x + SB_COL_TOTAL, middle, pixels, SB_CENTER, color);
    SB_DrawPing(row->ping, x + SB_COL_PING - 32.0f, middle, size, row->dead);
    // Bots have no ping, the server sends a word
    SB_Text(
        &sbText,
        isdigit((unsigned char)row->ping[0]) ? va("%s ms", row->ping) : row->ping,
        x + SB_COL_PING - 12.0f,
        middle,
        pixels,
        SB_LEFT,
        color
    );
}

static void SB_DrawColumnNames(float x, float y)
{
    SB_Icon(SB_ART "craneo", x + SB_COL_KILLS - 27.0f, y, 21.0f, sbWhite);
    SB_Text(&sbText, "Kills", x + SB_COL_KILLS - 8.0f, y, 19.0f, SB_LEFT, sbWhite);
    if (cgs.gametype > GT_TEAM) {
        SB_Icon(SB_ART "suma", x + SB_COL_TOTAL - 30.0f, y, 19.0f, sbWhite);
        SB_Text(&sbText, "Total", x + SB_COL_TOTAL - 10.0f, y, 19.0f, SB_LEFT, sbWhite);
    } else {
        SB_Icon(SB_ART "tachado", x + SB_COL_TOTAL - 42.0f, y, 20.0f, sbWhite);
        SB_Text(&sbText, "Muertes", x + SB_COL_TOTAL - 26.0f, y, 19.0f, SB_LEFT, sbWhite);
    }
    SB_Text(&sbText, "Ping", x + SB_COL_PING, y, 19.0f, SB_CENTER, sbWhite);
}

static void SB_DrawTeam(int team, float x, float y, float rowHeight, qboolean columnNames)
{
    const sbStyle_t *style = &sbStyles[team == TEAM_ALLIES ? 0 : team == TEAM_AXIS ? 1 : 2];
    const float      h     = SB_TeamHeight(team, rowHeight);
    const float      body  = h - SB_TEAM_HEADER;
    const float      mark  = Q_min(240.0f, body * 0.96f);
    const vec4_t     faint = {1.0f, 1.0f, 1.0f, 0.07f};
    const vec4_t     fill  = {style->fill[0], style->fill[1], style->fill[2], style->fill[3] * sbInner[3]};
    const char      *name  = team == TEAM_ALLIES ? "Allies" : team == TEAM_AXIS ? "Axis" : "Jugadores";
    float            rowY  = y + SB_TEAM_HEADER;
    int              i, count = 0;

    SB_Frame(SB_ART "relleno", x, y, SB_TEAM_WIDTH, h, 12.0f, fill);
    if (style->watermark) {
        SB_Icon(style->watermark, x + 413.0f, y + SB_TEAM_HEADER + body * 0.5f, mark, faint);
    }

    SB_Pic(style->header, x, y, SB_TEAM_WIDTH, SB_TEAM_HEADER, sbPanel);
    if (style->badge) {
        SB_Icon(style->badge, x + 43.0f, y + 25.0f, 42.0f, sbOpaque);
    }
    SB_Text(&sbTitle, name, x + (style->badge ? 81.0f : 24.0f), y + 25.0f, 32.0f, SB_LEFT, sbCream);
    if (columnNames) {
        SB_DrawColumnNames(x, y + 26.0f);
    }

    for (i = 0; i < sb.numRows; i++) {
        if (!SB_InTeam(&sb.rows[i], team)) {
            continue;
        }
        if (count & 1) {
            SB_Box(x + 2.0f, rowY, SB_TEAM_WIDTH - 4.0f, rowHeight, style->stripe);
        }
        if (count) {
            SB_Box(x + 1.0f, rowY, SB_TEAM_WIDTH - 2.0f, 1.0f, style->line);
        }
        rowY += rowHeight;
        count++;
    }

    SB_Frame(SB_ART "borde", x, y, SB_TEAM_WIDTH, h, 12.0f, style->line);

    // The own row covers the lines around it
    rowY = y + SB_TEAM_HEADER;
    for (i = 0; i < sb.numRows; i++) {
        if (SB_InTeam(&sb.rows[i], team)) {
            SB_DrawRow(&sb.rows[i], team, x, rowY, rowHeight);
            rowY += rowHeight;
        }
    }
}

static float SB_DrawObjective(int team, float x, float y)
{
    int i;

    for (i = 1; i <= 3; i++) {
        const char *text =
            cgi.Cvar_Get(va("cg_obj_%stext%i", team == TEAM_ALLIES ? "allied" : "axis", i), "", 0)->string;

        while (*text == ' ' || *text == '-') {
            text++;
        }
        if (*text) {
            y = SB_TextWrap(text, x, y, 19.0f, SB_CARD_WIDTH - 74.0f, 26.0f);
        }
    }

    return y;
}

// With the round bar on screen, the card tells what the bar does not
static float SB_DrawTeamObjective(int team, float x, float y)
{
    SB_Icon(team == TEAM_ALLIES ? SB_ART "redondel-aliados" : SB_ART "redondel-eje", x + 34.0f, y + 30.0f, 40.0f, sbOpaque);
    SB_Text(&sbTitle, team == TEAM_ALLIES ? "Aliados" : "Eje", x + 66.0f, y + 30.0f, 23.0f, SB_LEFT, sbWhite);
    return SB_DrawObjective(team, x + 66.0f, y + 62.0f);
}

static void SB_DrawTeamSummary(int team, float x, float y)
{
    const qboolean rounds = (qboolean)(cgs.gametype >= GT_TEAM_ROUNDS);
    int            players, alive;

    SB_CountTeam(team, &players, &alive);

    SB_Icon(team == TEAM_ALLIES ? SB_ART "redondel-aliados" : SB_ART "redondel-eje", x + 60.0f, y, 66.0f, sbOpaque);
    SB_Text(&sbTitle, team == TEAM_ALLIES ? "Aliados" : "Eje", x + 111.0f, y - 25.0f, 22.0f, SB_LEFT, sbWhite);
    if (CG_RoundBarEnabled()) {
        SB_Text(&sbText, va("Jugadores: %i", players), x + 111.0f, y + 4.0f, 20.0f, SB_LEFT, sbWhite);
        return;
    }

    SB_Text(
        &sbText,
        rounds ? va("Vivos: %i / %i", alive, players) : va("Jugadores: %i", players),
        x + 111.0f,
        y + 2.0f,
        20.0f,
        SB_LEFT,
        sbWhite
    );
    SB_Text(
        &sbText,
        va(rounds ? "Rondas: %i" : "Kills: %i", sb.teamScore[team - TEAM_ALLIES]),
        x + 111.0f,
        y + 27.0f,
        20.0f,
        SB_LEFT,
        sbWhite
    );
}

static void SB_DrawPlayerSummary(const char *title, const sbRow_t *row, const char *second, float x, float y)
{
    SB_Text(&sbTitle, title, x + 66.0f, y + 26.0f, 23.0f, SB_LEFT, sbWhite);
    SB_TextFit(
        &sbText, row ? cg.clientinfo[row->clientNum].name : "-", x + 66.0f, y + 55.0f, 19.0f, SB_CARD_WIDTH - 74.0f, sbWhite
    );
    SB_Text(&sbText, second, x + 66.0f, y + 81.0f, 19.0f, SB_LEFT, sbGray);
}

// The same parts as the card of the objectives
static void SB_DrawFreeForAll(float x, float y)
{
    const int      limit  = atoi(Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "fraglimit"));
    const float    lineX  = x + 11.0f;
    const float    lineW  = SB_CARD_WIDTH - 22.0f;
    const sbRow_t *leader = NULL;
    const sbRow_t *own    = NULL;
    int            place  = 1;
    int            i;

    for (i = 0; i < sb.numRows; i++) {
        if (!leader || sb.rows[i].kills > leader->kills) {
            leader = &sb.rows[i];
        }
        if (sb.rows[i].clientNum == cg.snap->ps.clientNum && !(cg.snap->ps.pm_flags & PMF_SPECTATING)) {
            own   = &sb.rows[i];
            place = i + 1;
        }
    }
    if (leader && leader->kills <= 0) {
        leader = NULL;
    }

    SB_Icon(SB_ART "mira", x + 34.0f, y + 39.0f, 38.0f, sbOpaque);
    SB_Text(&sbTitle, "Objetivo", x + 66.0f, y + 39.0f, 26.0f, SB_LEFT, sbCream);
    SB_Box(lineX, y + 64.0f, lineW, 1.0f, sbLine);
    y = SB_TextWrap(
        limit > 0 ? va("Ser el primero en llegar a %i frags", limit) : "Terminar con m\xE1s frags que los dem\xE1s",
        x + 66.0f,
        y + 88.0f,
        19.0f,
        SB_CARD_WIDTH - 74.0f,
        26.0f
    );

    SB_Box(lineX, y + 2.0f, lineW, 1.0f, sbLine);
    y += 6.0f;
    SB_Icon(SB_ART "laurel", x + 34.0f, y + 30.0f, 52.0f, sbGold);
    SB_Icon(SB_ART "casco-aliado", x + 34.0f, y + 30.0f, 26.0f, sbGold);
    SB_DrawPlayerSummary("L\xED" "der", leader, leader ? va("%i frags", leader->kills) : "", x, y);

    if (own) {
        y += 102.0f;
        SB_Box(lineX, y, lineW, 1.0f, sbLine);
        SB_Icon(SB_ART "flecha", x + 34.0f, y + 30.0f, 34.0f, sbOpaque);
        SB_DrawPlayerSummary("T\xFA", own, va("Puesto %i de %i", place, sb.numRows), x, y);
    }
}

static void SB_DrawCard(float x, float y, float h)
{
    const char *picture = cgi.Cvar_Get("cg_scoreboardpic", "", 0)->string;
    const float lineX   = x + 11.0f;
    const float lineW   = SB_CARD_WIDTH - 22.0f;

    SB_Frame(SB_ART "tarjeta", x, y, SB_CARD_WIDTH, h, 14.0f, sbInner);

    if (picture[0]) {
        const qhandle_t shader = cgi.R_RegisterShader(picture);

        if (shader) {
            cgi.R_SetColor(sbOpaque);
            // The pictures are square, show their central band
            SB_Part(x + 4.0f, y + 7.0f, SB_CARD_WIDTH - 8.0f, 140.0f, 0.0f, 0.2f, 1.0f, 0.8f, shader);
            SB_Box(x + 4.0f, y + 7.0f, SB_CARD_WIDTH - 8.0f, 140.0f, sbSepia);
        }
        SB_Box(x + 2.0f, y + 147.0f, SB_CARD_WIDTH - 4.0f, 1.5f, sbLine);
        y += 147.0f;
    }

    if (cgs.gametype == GT_OBJECTIVE && CG_RoundBarEnabled()) {
        SB_Icon(SB_ART "mira", x + 34.0f, y + 39.0f, 38.0f, sbOpaque);
        SB_Text(&sbTitle, "Objetivos", x + 66.0f, y + 39.0f, 26.0f, SB_LEFT, sbCream);
        SB_Box(lineX, y + 64.0f, lineW, 1.0f, sbLine);
        y = SB_DrawTeamObjective(TEAM_ALLIES, x, y + 68.0f);
        SB_Box(lineX, y + 4.0f, lineW, 1.0f, sbLine);
        SB_DrawTeamObjective(TEAM_AXIS, x, y + 8.0f);
        return;
    }

    if (cgs.gametype == GT_OBJECTIVE) {
        const int team = cg.snap->ps.stats[STAT_TEAM];

        SB_Icon(SB_ART "mira", x + 34.0f, y + 39.0f, 38.0f, sbOpaque);
        SB_Text(&sbTitle, "Objetivo", x + 66.0f, y + 39.0f, 26.0f, SB_LEFT, sbCream);
        SB_Box(lineX, y + 64.0f, lineW, 1.0f, sbLine);
        y += 86.0f;
        if (team == TEAM_AXIS) {
            y = SB_DrawObjective(TEAM_AXIS, x + 66.0f, y);
        } else {
            y = SB_DrawObjective(TEAM_ALLIES, x + 66.0f, y);
        }
        SB_Box(lineX, y + 8.0f, lineW, 1.5f, sbLine);
        y += 8.0f;
    }

    if (cgs.gametype > GT_FFA) {
        SB_DrawTeamSummary(TEAM_ALLIES, x, y + 58.0f);
        SB_Box(lineX, y + 113.0f, lineW, 1.0f, sbLine);
        SB_DrawTeamSummary(TEAM_AXIS, x, y + 168.0f);
    } else {
        SB_DrawFreeForAll(x, y);
    }
}

static void SB_DrawHeader(float x, float y)
{
    const char *type  = SB_GameTypeName();
    const char *hint  = sbPinned ? "Elige un jugador  \xB7  Clic derecho: cerrar" : "Clic derecho: ver jugadores";
    float       textX = x + 166.0f;

    SB_Pic(SB_ART "cabecera", x + 1.0f, y + 1.0f, SB_WIDTH - 2.0f, SB_HEADER, sbPanel);
    SB_Icon(SB_ART "emblema", x + 91.0f, y + 52.0f, 98.0f, sbOpaque);

    SB_Text(&sbTitle, type, textX, y + 35.0f, 40.0f, SB_LEFT, sbCream);
    textX += SB_TextWidth(&sbTitle, type, 40.0f) + 21.0f;
    SB_Box(textX, y + 18.0f, 2.0f, 32.0f, sbGray);
    SB_TextFit(&sbTitle, SB_MapName(), textX + 23.0f, y + 34.0f, 36.0f, x + 1140.0f - textX, sbCream);
    SB_TextFit(
        &sbText,
        Info_ValueForKey(CG_ConfigString(CS_SERVERINFO), "sv_hostname"),
        x + 166.0f,
        y + 75.0f,
        24.0f,
        720.0f,
        sbGray
    );

    SB_Text(
        &sbText,
        hint,
        x + 1322.0f - SB_TextWidth(&sbText, hint, 19.0f),
        y + 75.0f,
        19.0f,
        SB_LEFT,
        sbPinned ? sbGold : sbGray
    );

    if (cg.matchStartTime != -1 && cgs.matchEndTime && !CG_TopBarsWanted()) {
        const int   seconds = Q_max(0, (cgs.matchEndTime - cg.time) / 1000);
        const char *clock   = va("%i:%02i", seconds / 60, seconds % 60);
        const float clockX  = x + 1322.0f - SB_TextWidth(&sbTitle, clock, 44.0f);

        SB_Text(&sbTitle, clock, clockX, y + 38.0f, 44.0f, SB_LEFT, sbCream);
        SB_Icon(SB_ART "cronometro", clockX - 28.0f, y + 35.0f, 34.0f, sbCream);
    }
}

void CG_DrawModernScoreboard(void)
{
    const qboolean teams = (qboolean)(cgs.gametype > GT_FFA);
    const sbRow_t *profile;
    char           spectators[1024];
    float          x, y, screenHeight, body, rowHeight, tables, maxBody;
    int            i;

    if (!cg.snap || !cg.showScores || !sb.received || !CG_UseModernScoreboard() || CG_EndScreenShown()) {
        return;
    }

    SB_BeginDraw();
    if (!cg_scoreboardAlpha) {
        cg_scoreboardAlpha = cgi.Cvar_Get("cg_scoreboardAlpha", "0.75", CVAR_ARCHIVE);
    }
    VectorSet(sbPanel, 1.0f, 1.0f, 1.0f);
    VectorSet(sbInner, 1.0f, 1.0f, 1.0f);
    sbPanel[3] = Q_clamp_float(cg_scoreboardAlpha->value, 0.3f, 1.0f);
    sbInner[3] = sbPanel[3] * sbPanel[3] * sbPanel[3];
    screenHeight = cgs.glconfig.vidHeight / sbScale;

    spectators[0] = 0;
    for (i = 0; i < sb.numRows; i++) {
        if (SB_IsSpectator(&sb.rows[i])) {
            if (spectators[0]) {
                Q_strcat(spectators, sizeof(spectators), "  \xB7  ");
            }
            Q_strcat(spectators, sizeof(spectators), cg.clientinfo[sb.rows[i].clientNum].name);
        }
    }

    // Shrink the rows until everybody fits
    maxBody = screenHeight - SB_TOP - 24.0f - SB_HEADER - 2.0f * SB_PADDING - (spectators[0] ? SB_FOOTER : 0.0f);
    for (rowHeight = SB_ROW_MAX;; rowHeight -= 0.5f) {
        if (teams) {
            tables = SB_TeamHeight(TEAM_ALLIES, rowHeight) + SB_TEAM_GAP + SB_TeamHeight(TEAM_AXIS, rowHeight);
        } else {
            tables = SB_TeamHeight(0, rowHeight);
        }
        if (tables <= maxBody || rowHeight <= SB_ROW_MIN) {
            break;
        }
    }

    body = Q_max(tables, SB_BODY_MIN);
    x    = (cgs.glconfig.vidWidth / sbScale - SB_WIDTH) * 0.5f;
    y    = SB_TOP;

    SB_Frame(
        SB_ART "panel",
        x,
        y,
        SB_WIDTH,
        SB_HEADER + 2.0f * SB_PADDING + body + (spectators[0] ? SB_FOOTER : 0.0f),
        18.0f,
        sbPanel
    );
    SB_DrawHeader(x, y);
    y += SB_HEADER + SB_PADDING;

    profile = CG_ScoresPinned() ? SB_FindRow(sbSelected) : NULL;
    if (profile) {
        SB_Frame(SB_ART "tarjeta", x + 19.0f, y, SB_CARD_WIDTH, body, 14.0f, sbInner);
        SB_DrawProfile(profile, x + 19.0f, y, SB_CARD_WIDTH, body);
    } else {
        SB_DrawCard(x + 19.0f, y, body);
    }
    sbHover = -1;
    if (teams) {
        SB_DrawTeam(TEAM_ALLIES, x + SB_TEAM_X, y, rowHeight, qtrue);
        SB_DrawTeam(
            TEAM_AXIS, x + SB_TEAM_X, y + SB_TeamHeight(TEAM_ALLIES, rowHeight) + SB_TEAM_GAP, rowHeight, qfalse
        );
    } else {
        SB_DrawTeam(0, x + SB_TEAM_X, y, rowHeight, qtrue);
    }

    if (spectators[0]) {
        y += body + SB_PADDING + 5.0f;
        SB_Text(&sbText, "Espectadores", x + 30.0f, y, 19.0f, SB_LEFT, sbGray);
        SB_TextFit(&sbText, spectators, x + SB_TEAM_X, y, 19.0f, SB_TEAM_WIDTH, sbWhite);
    }

    cgi.R_SetColor(NULL);
}
