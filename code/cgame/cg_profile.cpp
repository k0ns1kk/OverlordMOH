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
// Profile of a player, next to the scoreboard. It only has what the server already told to everybody:
// the table of the scores and the sentences of the deaths.

#include "cg_modern_ui.h"

#define PR_PAD     20.0f
#define PR_WEAPONS 3

static const vec4_t prWhite  = {0.94f, 0.94f, 0.91f, 1.0f};
static const vec4_t prCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t prGray   = {0.72f, 0.70f, 0.66f, 1.0f};
static const vec4_t prGold   = {0.98f, 0.80f, 0.30f, 1.0f};
static const vec4_t prLine   = {0.50f, 0.45f, 0.36f, 0.55f};
static const vec4_t prOpaque = {1.0f, 1.0f, 1.0f, 1.0f};
static const vec4_t prSides[3] = {
    {0.93f, 0.79f, 0.50f, 1.0f},
    {0.62f, 0.82f, 1.0f, 1.0f},
    {1.0f, 0.60f, 0.56f, 1.0f}
};

static void PR_Line(float x, float y, float w)
{
    cgi.R_SetColor(prLine);
    cgi.R_DrawBox((x + 11.0f) * sbScale, y * sbScale, (w - 22.0f) * sbScale, sbScale);
}

static void PR_Row(const char *name, const char *value, float x, float y, float w)
{
    SB_Text(&sbText, name, x + PR_PAD, y, 18.0f, SB_LEFT, prGray);
    SB_Text(&sbText, value, x + w - PR_PAD - SB_TextWidth(&sbText, value, 18.0f), y, 18.0f, SB_LEFT, prWhite);
}

static void PR_Number(const char *value, const char *name, float x, float y, const vec4_t color)
{
    SB_Text(&sbTitle, value, x, y, 31.0f, SB_CENTER, color);
    SB_Text(&sbText, name, x, y + 27.0f, 16.0f, SB_CENTER, prGray);
}

static const char *PR_Ratio(int kills, int deaths)
{
    static char text[16];
    char       *dot;

    if (!kills && !deaths) {
        return "-";
    }
    Com_sprintf(text, sizeof(text), "%.2f", (float)kills / Q_max(deaths, 1));
    dot  = strchr(text, '.');
    if (dot) {
        *dot = ',';
    }
    return text;
}

// What the service counted of the matches of the account
static void PR_Account(const playerStats_t *stats, float x, float y, float w)
{
    SB_Text(&sbTitle, "En Overlord", x + PR_PAD, y, 18.0f, SB_LEFT, prGold);
    if (!stats->matches) {
        SB_Text(&sbText, "Sin partidas registradas", x + PR_PAD, y + 25.0f, 18.0f, SB_LEFT, prGray);
        return;
    }
    PR_Row("Partidas", va("%i (%i%% gan.)", stats->matches, stats->winPercent), x, y + 25.0f, w);
    if (stats->average == PLAYER_NO_AVERAGE) {
        PR_Row("Frags por partida", "-", x, y + 49.0f, w);
        return;
    }
    PR_Row(
        "Frags por partida",
        va("%s%i,%i", stats->average < 0 ? "-" : "", abs(stats->average) / 10, abs(stats->average) % 10),
        x,
        y + 49.0f,
        w
    );
    PR_Row("Mejor partida", va("%i", stats->best), x, y + 73.0f, w);
}

static void PR_Weapons(const kfStats_t *stats, int rows, float x, float y, float w)
{
    qboolean used[ARRAY_LEN(stats->weapons)] = {qfalse};
    int      place;

    for (place = 0; place < rows; place++) {
        const float rowY = y + 32.0f * place;
        int         best = -1;
        size_t      i;

        for (i = 0; i < ARRAY_LEN(stats->weapons) && stats->weapons[i]; i++) {
            if (!used[i] && (best == -1 || stats->weaponKills[i] > stats->weaponKills[best])) {
                best = i;
            }
        }
        if (best == -1) {
            if (!place) {
                SB_Text(&sbText, "Todav\xED" "a sin bajas", x + PR_PAD, rowY, 18.0f, SB_LEFT, prGray);
            }
            return;
        }

        used[best] = qtrue;
        if (!Q_stricmp(stats->weapons[best], SB_ART "craneo") || !Q_stricmp(stats->weapons[best], SB_ART "arma-granada")) {
            SB_Icon(stats->weapons[best], x + PR_PAD + 32.0f, rowY, 27.0f, prWhite);
        } else {
            SB_Pic(stats->weapons[best], x + PR_PAD, rowY - 16.0f, 64.0f, 32.0f, prWhite);
        }
        PR_Row("", va(stats->weaponKills[best] == 1 ? "%i baja" : "%i bajas", stats->weaponKills[best]), x, rowY, w);
    }
}

void SB_DrawProfile(const sbRow_t *row, float x, float y, float w, float h)
{
    static const kfStats_t none = {{0}};
    const char      *name   = cg.clientinfo[row->clientNum].name;
    const kfStats_t *stats  = KF_Stats(row->clientNum);
    const qboolean   rounds = (qboolean)(cgs.gametype >= GT_TEAM_ROUNDS);
    const int        side   = cgs.gametype <= GT_FFA ? 0 : row->team == TEAM_AXIS ? 2 : row->team == TEAM_ALLIES ? 1 : 0;
    const float      middle = x + w * 0.5f;
    float            pixels = 26.0f;
    int              kills, deaths;
    const char      *account;
    const playerStats_t *total;

    if (strcmp(stats->name, name)) {
        // of somebody else that had this place
        stats = &none;
    }
    // By rounds the server does not send the deaths, both are the ones seen so that the ratio is right
    kills  = rounds ? stats->kills : row->kills;
    deaths = rounds ? stats->deaths : row->total;

    account = cgi.PlayerAccount(row->clientNum);
    if (cgi.PlayerPicture(row->clientNum)) {
        SB_PlayerFace(row->clientNum, 0, qfalse, middle, y + 62.0f, 0.0f, 83.0f, prOpaque);
    } else {
        SB_PlayerIcon(side == 2 ? TEAM_AXIS : TEAM_ALLIES, row->dead, middle, y + 60.0f, 54.0f, prSides[side]);
    }
    SB_Icon(SB_ART "mapa-aro", middle, y + 62.0f, 96.0f, prOpaque);

    while (pixels > 15.0f && SB_TextWidth(&sbTitle, name, pixels) > w - 2.0f * PR_PAD) {
        pixels -= 1.0f;
    }
    SB_TextFit(
        &sbTitle,
        name,
        middle - Q_min(SB_TextWidth(&sbTitle, name, pixels), w - 2.0f * PR_PAD) * 0.5f,
        y + 130.0f,
        pixels,
        w - 2.0f * PR_PAD,
        row->clientNum == cg.snap->ps.clientNum ? prGold : prCream
    );
    SB_Text(
        &sbText,
        va("%s  \xB7  ID %i", side == 1 ? "Aliados" : side == 2 ? "Eje" : cgs.gametype <= GT_FFA ? "Jugador" : "Espectador", row->clientNum),
        middle,
        y + 156.0f,
        18.0f,
        SB_CENTER,
        prSides[side]
    );

    PR_Line(x, y + 176.0f, w);
    PR_Number(va("%i", kills), "Bajas", x + w * 0.19f, y + 202.0f, prWhite);
    PR_Number(va("%i", deaths), "Muertes", x + w * 0.5f, y + 202.0f, prWhite);
    PR_Number(PR_Ratio(kills, deaths), "K/D", x + w * 0.81f, y + 202.0f, prGold);

    PR_Line(x, y + 250.0f, w);
    PR_Row(
        "A la cabeza",
        stats->kills ? va("%i (%i%%)", stats->heads, stats->heads * 100 / stats->kills) : "0",
        x,
        y + 271.0f,
        w
    );
    PR_Row("Con granada", va("%i", stats->grenades), x, y + 298.0f, w);
    PR_Row("Mejor racha", va("%i", stats->bestStreak), x, y + 325.0f, w);

    total = cgi.PlayerStats(row->clientNum);
    if (total) {
        // The ping and the time leave their place, the table already has the ping
        PR_Line(x, y + 346.0f, w);
        PR_Weapons(stats, Q_max(1, Q_min(PR_WEAPONS, 1 + (int)((h - 528.0f) / 32.0f))), x, y + 368.0f, w);
        PR_Line(x, y + h - 141.0f, w);
        PR_Account(total, x, y + h - 122.0f, w);
        SB_Text(&sbText, va("Overlord: %s", account), middle, y + h - 16.0f, 15.0f, SB_CENTER, prGray);
        return;
    }

    PR_Row("Conectado", row->time, x, y + 352.0f, w);
    PR_Row("Ping", isdigit((unsigned char)row->ping[0]) ? va("%s ms", row->ping) : row->ping, x, y + 379.0f, w);

    PR_Line(x, y + 400.0f, w);
    PR_Weapons(stats, PR_WEAPONS, x, y + 424.0f, w);
    SB_Text(&sbText, *account ? va("Overlord: %s", account) : "Contado desde que entraste", middle, y + h - 16.0f, 15.0f, SB_CENTER, prGray);
}
