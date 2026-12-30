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
// End of the match: the result, the best players and what the player did.
// The table comes from the server. The headshots, streaks and weapons are the ones that the kill feed saw.

#include "cg_local.h"
#include "cg_modern_ui.h"

#define EN_WIDTH   1200.0f
#define EN_HEIGHT  640.0f
#define EN_Y       206.0f // the chat stays visible above
#define EN_PAD     28.0f
#define EN_GAP     20.0f
#define EN_BEST    3

static qboolean enTable; // the player holds the key of the scores

static const vec4_t enWhite  = {0.95f, 0.94f, 0.91f, 1.0f};
static const vec4_t enCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t enGray   = {0.70f, 0.68f, 0.64f, 1.0f};
static const vec4_t enGold   = {0.96f, 0.76f, 0.30f, 1.0f};
static const vec4_t enPanel  = {1.0f, 1.0f, 1.0f, 0.96f};
static const vec4_t enCard   = {0.12f, 0.125f, 0.13f, 0.92f};
static const vec4_t enLine   = {0.50f, 0.45f, 0.36f, 0.55f};
static const vec4_t enWin    = {0.52f, 0.80f, 0.42f, 1.0f};
static const vec4_t enLose   = {0.88f, 0.40f, 0.34f, 1.0f};
static const vec4_t enOpaque = {1.0f, 1.0f, 1.0f, 1.0f};
static const vec4_t enShade  = {0.0f, 0.0f, 0.0f, 0.45f};
static const vec4_t enPlaces[EN_BEST] = {
    {0.96f, 0.76f, 0.30f, 1.0f},
    {0.78f, 0.80f, 0.83f, 1.0f},
    {0.80f, 0.54f, 0.34f, 1.0f}
};
static const vec4_t enSides[3] = {
    {0.93f, 0.79f, 0.50f, 1.0f},
    {0.62f, 0.82f, 1.0f, 1.0f},
    {1.0f, 0.60f, 0.56f, 1.0f}
};

void CG_EndScreenTable(qboolean shown)
{
    enTable = shown;
}

// Between two rounds the server also shows the scores, but it does not stop the players
qboolean CG_EndScreenShown(void)
{
    const int flags = PMF_INTERMISSION | PMF_FROZEN;

    return (qboolean)(cg.snap && !enTable && (cg.snap->ps.pm_flags & flags) == flags && SB_Data()->received
                      && cg_protocol < PROTOCOL_MOHTA_MIN && CG_UseModernScoreboard());
}

static qboolean EN_Rounds(void)
{
    return (qboolean)(cgs.gametype >= GT_TEAM_ROUNDS);
}

// By rounds the first number is only of the last one
static int EN_Kills(const sbRow_t *row)
{
    return EN_Rounds() ? row->total : row->kills;
}

static qboolean EN_Plays(const sbRow_t *row)
{
    return (qboolean)(cgs.gametype <= GT_FFA || row->team == TEAM_ALLIES || row->team == TEAM_AXIS);
}

// The best ones first. Returns how many there are
static int EN_Sort(const sbRow_t **order)
{
    const sbData_t *data  = SB_Data();
    int             count = 0;
    int             i, j;

    for (i = 0; i < data->numRows; i++) {
        const sbRow_t *row = &data->rows[i];

        if (!EN_Plays(row)) {
            continue;
        }
        for (j = count++; j > 0; j--) {
            const sbRow_t *other = order[j - 1];

            if (EN_Kills(other) > EN_Kills(row)
                || (EN_Kills(other) == EN_Kills(row) && (EN_Rounds() || other->total <= row->total))) {
                break;
            }
            order[j] = other;
        }
        order[j] = row;
    }
    return count;
}

static const char *EN_ModeName(void)
{
    switch (cgs.gametype) {
    case GT_FFA:
        return "Todos contra todos";
    case GT_TEAM:
        return "Por equipos";
    case GT_TEAM_ROUNDS:
        return "Por rondas";
    default:
        return "Por objetivos";
    }
}

static void EN_Box(float x, float y, float w, float h, const vec4_t color)
{
    cgi.R_SetColor(color);
    cgi.R_DrawBox(x * sbScale, y * sbScale, w * sbScale, h * sbScale);
}

static void EN_TextRight(const sbFont_t *font, const char *text, float x, float y, float pixels, const vec4_t color)
{
    SB_Text(font, text, x - SB_TextWidth(font, text, pixels), y, pixels, SB_LEFT, color);
}

static void EN_DrawResult(const sbRow_t **order, int count, int place, float x, float y)
{
    const sbData_t *data   = SB_Data();
    const int       own    = cg.snap->ps.stats[STAT_TEAM];
    const char     *title  = "Fin de la partida";
    const char     *detail = "";
    const float    *color  = enCream;

    if (cgs.gametype > GT_FFA) {
        const int   winner = data->teamScore[0] > data->teamScore[1]   ? TEAM_ALLIES
                             : data->teamScore[1] > data->teamScore[0] ? TEAM_AXIS
                                                                       : TEAM_NONE;
        const float right  = x + EN_WIDTH - EN_PAD - 24.0f;

        detail = winner == TEAM_ALLIES ? "Ganaron los Aliados" : winner == TEAM_AXIS ? "Gan\xF3 el Eje" : "Nadie sac\xF3 ventaja";
        if (winner == TEAM_NONE) {
            title = "Empate";
        } else if (own == TEAM_ALLIES || own == TEAM_AXIS) {
            title = own == winner ? "Victoria" : "Derrota";
            color = own == winner ? enWin : enLose;
        }

        SB_Icon(SB_ART "redondel-aliados", right - 288.0f, y + 58.0f, 62.0f, enOpaque);
        SB_Text(&sbTitle, va("%i", data->teamScore[0]), right - 204.0f, y + 57.0f, 64.0f, SB_CENTER, enSides[1]);
        SB_Text(&sbText, EN_Rounds() ? "rondas" : "bajas", right - 144.0f, y + 57.0f, 19.0f, SB_CENTER, enGray);
        SB_Text(&sbTitle, va("%i", data->teamScore[1]), right - 84.0f, y + 57.0f, 64.0f, SB_CENTER, enSides[2]);
        SB_Icon(SB_ART "redondel-eje", right - 8.0f, y + 58.0f, 62.0f, enOpaque);
    } else if (count) {
        if (place == 1) {
            title = "Victoria";
            color = enWin;
        } else if (place) {
            title = va("Puesto %i de %i", place, count);
        }
        detail = va("Gan\xF3 %s", cg.clientinfo[order[0]->clientNum].name);
    }

    SB_Text(&sbTitle, title, x + EN_PAD, y + 42.0f, 54.0f, SB_LEFT, color);
    SB_TextFit(
        &sbText,
        va("%s%s%s  \xB7  %s", detail, *detail ? "  \xB7  " : "", SB_MapName(), EN_ModeName()),
        x + EN_PAD,
        y + 88.0f,
        22.0f,
        760.0f,
        enCream
    );
}

static void EN_DrawBest(const sbRow_t *row, int index, float x, float y, float w, float h)
{
    const int    side  = cgs.gametype <= GT_FFA ? 0 : row->team == TEAM_AXIS ? 2 : 1;
    const char  *kills = va("%i", EN_Kills(row));
    const vec4_t faint = {enPlaces[index][0], enPlaces[index][1], enPlaces[index][2], 0.16f};
    float        width;

    SB_Frame(SB_ART "relleno", x, y, w, h, 12.0f, enCard);
    SB_Icon(SB_ART "laurel", x + w - 78.0f, y + h * 0.5f, 140.0f, faint);
    SB_Frame(SB_ART "borde", x, y, w, h, 12.0f, index ? enLine : enGold);

    SB_Text(&sbTitle, va("%i\xBA", index + 1), x + 22.0f, y + 34.0f, 34.0f, SB_LEFT, enPlaces[index]);
    SB_PlayerFace(row->clientNum, side == 2 ? TEAM_AXIS : TEAM_ALLIES, qfalse, x + 96.0f, y + 34.0f, 40.0f, 42.0f, enSides[side]);
    SB_TextFit(
        &sbTitle, cg.clientinfo[row->clientNum].name, x + 124.0f, y + 34.0f, 25.0f, w - 140.0f,
        row->clientNum == cg.snap->ps.clientNum ? enGold : enWhite
    );

    SB_Text(&sbTitle, kills, x + 22.0f, y + 92.0f, 54.0f, SB_LEFT, enWhite);
    width = SB_TextWidth(&sbTitle, kills, 54.0f);
    SB_Text(&sbText, EN_Kills(row) == 1 ? "baja" : "bajas", x + 32.0f + width, y + 100.0f, 21.0f, SB_LEFT, enGray);
    if (!EN_Rounds()) {
        SB_Text(
            &sbText,
            va(row->total == 1 ? "%i muerte" : "%i muertes", row->total),
            x + 110.0f + width,
            y + 100.0f,
            21.0f,
            SB_LEFT,
            enGray
        );
    }
}

static void EN_DrawStat(const char *value, const char *name, float x, float y)
{
    SB_Text(&sbTitle, value, x, y, 38.0f, SB_CENTER, enWhite);
    SB_Text(&sbText, name, x, y + 34.0f, 17.0f, SB_CENTER, enGray);
}

static void EN_DrawOwn(const sbRow_t *own, int place, int count, float x, float y, float w, float h)
{
    const kfStats_t *stats  = KF_Stats(cg.snap->ps.clientNum);
    const float      step   = w / 4.0f;
    const char      *weapon = NULL;
    int              most   = 0;
    size_t           i;

    SB_Frame(SB_ART "relleno", x, y, w, h, 12.0f, enCard);
    SB_Text(&sbTitle, "Tu partida", x + 22.0f, y + 30.0f, 25.0f, SB_LEFT, enCream);
    if (!own) {
        SB_Text(&sbText, "La viste como espectador", x + 22.0f, y + 78.0f, 20.0f, SB_LEFT, enGray);
        return;
    }
    EN_TextRight(&sbText, va("Puesto %i de %i", place, count), x + w - 22.0f, y + 30.0f, 20.0f, enGold);
    EN_Box(x + 22.0f, y + 54.0f, w - 44.0f, 1.0f, enLine);

    EN_DrawStat(va("%i", EN_Kills(own)), "bajas", x + step * 0.5f, y + 92.0f);
    EN_DrawStat(va("%i", EN_Rounds() ? stats->deaths : own->total), "muertes", x + step * 1.5f, y + 92.0f);
    EN_DrawStat(va("%i", stats->heads), "a la cabeza", x + step * 2.5f, y + 92.0f);
    EN_DrawStat(va("%i", stats->bestStreak), "mejor racha", x + step * 3.5f, y + 92.0f);

    for (i = 0; i < ARRAY_LEN(stats->weapons) && stats->weapons[i]; i++) {
        if (stats->weaponKills[i] > most) {
            most   = stats->weaponKills[i];
            weapon = stats->weapons[i];
        }
    }
    EN_Box(x + 22.0f, y + 152.0f, w - 44.0f, 1.0f, enLine);
    SB_Text(&sbText, "Tu mejor arma", x + 22.0f, y + 178.0f, 19.0f, SB_LEFT, enGray);
    if (weapon) {
        const qboolean gun = (qboolean)(Q_stricmp(weapon, SB_ART "craneo") && Q_stricmp(weapon, SB_ART "arma-granada"));

        SB_Pic(weapon, x + w - (gun ? 186.0f : 146.0f), y + (gun ? 162.0f : 164.0f), gun ? 64.0f : 28.0f, gun ? 32.0f : 28.0f, enWhite);
        EN_TextRight(&sbText, va(most == 1 ? "%i baja" : "%i bajas", most), x + w - 22.0f, y + 178.0f, 20.0f, enWhite);
    } else {
        EN_TextRight(&sbText, "-", x + w - 22.0f, y + 178.0f, 20.0f, enGray);
    }
}

// The player with the most of something, among the ones that are still here
static int EN_Most(const sbRow_t **order, int count, size_t offset, int *value)
{
    int best = -1;
    int i;

    *value = 0;
    for (i = 0; i < count; i++) {
        const int number = *(const int *)((const char *)KF_Stats(order[i]->clientNum) + offset);

        if (number > *value && !strcmp(KF_Stats(order[i]->clientNum)->name, cg.clientinfo[order[i]->clientNum].name)) {
            *value = number;
            best   = order[i]->clientNum;
        }
    }
    return best;
}

static void EN_DrawAwards(const sbRow_t **order, int count, float x, float y, float w, float h)
{
    static const struct {
        const char *icon;
        const char *name;
        size_t      offset;
    } awards[] = {
        {SB_ART "cabeza",       "M\xE1s tiros a la cabeza", offsetof(kfStats_t, heads)     },
        {SB_ART "racha",        "Mejor racha",             offsetof(kfStats_t, bestStreak)},
        {SB_ART "granada",      "M\xE1s bajas con granada", offsetof(kfStats_t, grenades)  },
    };
    size_t i;

    SB_Frame(SB_ART "relleno", x, y, w, h, 12.0f, enCard);
    SB_Text(&sbTitle, "Destacados", x + 22.0f, y + 30.0f, 25.0f, SB_LEFT, enCream);
    EN_TextRight(&sbText, "desde que entraste", x + w - 22.0f, y + 30.0f, 17.0f, enGray);
    EN_Box(x + 22.0f, y + 54.0f, w - 44.0f, 1.0f, enLine);

    for (i = 0; i < ARRAY_LEN(awards); i++) {
        const float rowY = y + 80.0f + 45.0f * i;
        int         value;
        const int   client = EN_Most(order, count, awards[i].offset, &value);

        SB_Icon(awards[i].icon, x + 36.0f, rowY, 27.0f, enGold);
        SB_Text(&sbText, awards[i].name, x + 60.0f, rowY, 19.0f, SB_LEFT, enGray);
        if (client != -1) {
            EN_TextRight(&sbTitle, va("%i", value), x + w - 22.0f, rowY, 25.0f, enWhite);
            SB_TextFit(&sbText, cg.clientinfo[client].name, x + 272.0f, rowY, 20.0f, w - 340.0f, enWhite);
        } else {
            EN_TextRight(&sbText, "nadie", x + w - 22.0f, rowY, 18.0f, enGray);
        }
    }
}

void CG_DrawEndScreen(void)
{
    const sbRow_t *order[MAX_CLIENTS];
    const sbRow_t *own   = NULL;
    const int      count = EN_Sort(order);
    const float    best  = (EN_WIDTH - 2.0f * EN_PAD - 2.0f * EN_GAP) / 3.0f;
    const float    half  = (EN_WIDTH - 2.0f * EN_PAD - EN_GAP) / 2.0f;
    int            place = 0;
    float          x, y;
    int            i;

    SB_BeginDraw();
    x = (cgs.glconfig.vidWidth / sbScale - EN_WIDTH) * 0.5f;
    y = Q_min(EN_Y, cgs.glconfig.vidHeight / sbScale - EN_HEIGHT - 20.0f);

    for (i = 0; i < count; i++) {
        if (order[i]->clientNum == cg.snap->ps.clientNum) {
            own   = order[i];
            place = i + 1;
        }
    }

    EN_Box(0.0f, y - 20.0f, cgs.glconfig.vidWidth / sbScale + 1.0f, cgs.glconfig.vidHeight / sbScale, enShade);
    SB_Frame(SB_ART "panel", x, y, EN_WIDTH, EN_HEIGHT, 18.0f, enPanel);
    EN_DrawResult(order, count, place, x, y);
    EN_Box(x + EN_PAD, y + 118.0f, EN_WIDTH - 2.0f * EN_PAD, 1.0f, enLine);

    SB_Text(&sbTitle, "Mejores jugadores", x + EN_PAD, y + 146.0f, 25.0f, SB_LEFT, enCream);
    for (i = 0; i < EN_BEST; i++) {
        if (i < count && EN_Kills(order[i]) > 0) {
            EN_DrawBest(order[i], i, x + EN_PAD + (best + EN_GAP) * i, y + 172.0f, best, 134.0f);
        } else {
            SB_Frame(SB_ART "relleno", x + EN_PAD + (best + EN_GAP) * i, y + 172.0f, best, 134.0f, 12.0f, enCard);
        }
    }

    EN_DrawOwn(own, place, count, x + EN_PAD, y + 330.0f, half, 210.0f);
    EN_DrawAwards(order, count, x + EN_PAD + half + EN_GAP, y + 330.0f, half, 210.0f);

    SB_Text(&sbText, "Tab: tabla completa", x + EN_PAD, y + 588.0f, 19.0f, SB_LEFT, enGray);
    EN_TextRight(&sbText, "Dispara para pasar al mapa siguiente", x + EN_WIDTH - EN_PAD, y + 588.0f, 19.0f, enGray);
    cgi.R_SetColor(NULL);
}
