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
// Kills at the top right: who, with what, to whom, and how many without dying.
// The base game only sends a sentence, its words tell the kind of weapon.

#include "cg_modern_ui.h"
#include "../qcommon/hud_parts.h"

#define KF_MAX    6
#define KF_TIME   7000
#define KF_FADE   600
#define KF_HEIGHT 32.0f
#define KF_PITCH  37.0f
#define KF_PIXELS 18.0f
#define KF_TOP    96.0f
#define KF_AREA_WIDTH 560.0f
#define KF_NAME_MAX 230.0f

typedef struct {
    int         time;
    int         attackerTeam; // -1 when nobody else did it
    int         victimTeam;
    int         attacker;
    int         victim;
    char        attackerName[64];
    char        victimName[64];
    const char *icon;
    qboolean    head;
    qboolean    grenade;
    int         streak; // of the attacker, with this one
} kill_t;

static kill_t kills[KF_MAX]; // the last one first
static int    numKills;
static int    streaks[MAX_CLIENTS]; // kills since the last death

static cvar_t *cg_killfeed;

static const vec4_t kfTeam[3] = {
    {0.92f, 0.90f, 0.84f, 1.0f},
    {0.55f, 0.77f, 1.0f, 1.0f},
    {1.0f, 0.55f, 0.50f, 1.0f}
};

static kfStats_t stats[MAX_CLIENTS];

const kfStats_t *KF_Stats(int client)
{
    return &stats[client];
}

// Of who has that place now, as another player can take it
static kfStats_t *KF_StatsOf(int client)
{
    kfStats_t *entry = &stats[client];

    if (strcmp(entry->name, cg.clientinfo[client].name)) {
        memset(entry, 0, sizeof(*entry));
        Q_strncpyz(entry->name, cg.clientinfo[client].name, sizeof(entry->name));
    }
    return entry;
}

static void KF_Count(const kill_t *kill)
{
    kfStats_t *entry;
    size_t     i;

    KF_StatsOf(kill->victim)->deaths++;
    if (!kill->streak) {
        // nobody, or a teammate
        return;
    }

    entry = KF_StatsOf(kill->attacker);
    entry->kills++;
    entry->heads += kill->head;
    entry->grenades += kill->grenade;
    entry->bestStreak = Q_max(entry->bestStreak, kill->streak);
    for (i = 0; i < ARRAY_LEN(entry->weapons); i++) {
        if (!entry->weapons[i] || !Q_stricmp(entry->weapons[i], kill->icon)) {
            entry->weapons[i] = kill->icon;
            entry->weaponKills[i]++;
            break;
        }
    }
}

void CG_ResetKillFeed(void)
{
    memset(stats, 0, sizeof(stats));
    numKills = 0;
    memset(streaks, 0, sizeof(streaks));
}

void KF_ResetStreak(int client)
{
    streaks[client] = 0;
}

// The expansions send the deaths in another way
qboolean CG_KillFeedEnabled(void)
{
    if (!cg_killfeed) {
        cg_killfeed = cgi.Cvar_Get("cg_killfeed", "1", CVAR_ARCHIVE);
    }

    return (qboolean)(cg.snap && cg_killfeed->integer && cg_hud->integer && cg_protocol < PROTOCOL_MOHTA_MIN
                      && cgs.gametype != GT_SINGLE_PLAYER);
}

static const char *KF_Icon(const char *text)
{
    static const struct {
        const char *words;
        const char *icon;
    } icons[] = {
        {"rifled by",         SB_ART "arma-fusil"        },
        {"sniped by",         SB_ART "arma-mira"         },
        {"perforated by",     SB_ART "arma-subfusil"     },
        {"machine-gunned by", SB_ART "arma-ametralladora"},
        {"gunned down by",    SB_ART "arma-pistola"      },
        {"buckshot by",       SB_ART "arma-escopeta"     },
        {"hunted down by",    SB_ART "arma-escopeta"     },
        {"grenade",           SB_ART "arma-granada"      },
        {"shrapnel",          SB_ART "arma-granada"      },
        {"catch with",        SB_ART "arma-granada"      },
        {"rocket",            SB_ART "arma-cohete"       },
        // The explosion of a rocket
        {"blown away by",     SB_ART "arma-cohete"       },
        {"blew himself up",   SB_ART "arma-cohete"       },
        {"bashed by",         SB_ART "arma-golpe"        },
        {"clubbed by",        SB_ART "arma-golpe"        },
    };
    size_t i;

    for (i = 0; i < ARRAY_LEN(icons); i++) {
        if (strstr(text, icons[i].words)) {
            return icons[i].icon;
        }
    }

    return SB_ART "craneo";
}

static int KF_Team(int client)
{
    const int team = CG_RoundBarEnabled() ? CG_RoundBarTeam(client) : 0;

    return team == TEAM_ALLIES ? 1 : team == TEAM_AXIS ? 2 : 0;
}

// text is the sentence without the name of the victim. attacker is -1 if it names nobody else.
// Without a victim, it is the whole sentence
void KF_Add(int victim, int attacker, const char *text)
{
    char    rest[256];
    char   *name;
    kill_t *kill = &kills[0];

    memmove(&kills[1], &kills[0], sizeof(kills[0]) * (KF_MAX - 1));
    numKills = Q_min(numKills + 1, KF_MAX);
    memset(kill, 0, sizeof(*kill));

    if (victim == -1) {
        kill->time         = cg.time;
        kill->attackerTeam = -1;
        kill->attacker     = -1;
        kill->victim       = -1;
        Q_strncpyz(kill->victimName, text, sizeof(kill->victimName));
        kill->victimName[strcspn(kill->victimName, "\n")] = 0;
        return;
    }

    // The name can have any word
    Q_strncpyz(rest, text, sizeof(rest));
    if (attacker != -1 && (name = strstr(rest, cg.clientinfo[attacker].name)) != NULL) {
        memset(name, '_', strlen(cg.clientinfo[attacker].name));
        Q_strncpyz(kill->attackerName, cg.clientinfo[attacker].name, sizeof(kill->attackerName));
    }

    kill->time         = cg.time;
    kill->attacker     = attacker;
    kill->victim       = victim;
    kill->attackerTeam = attacker == -1 ? -1 : KF_Team(attacker);
    kill->victimTeam   = KF_Team(victim);
    kill->icon         = KF_Icon(rest);
    kill->grenade      = (qboolean)!Q_stricmp(kill->icon, SB_ART "arma-granada");
    kill->head         = (qboolean)(strstr(rest, "in the head") || strstr(rest, "in the helmet"));
    Q_strncpyz(kill->victimName, cg.clientinfo[victim].name, sizeof(kill->victimName));

    streaks[victim] = 0;
    // A teammate does not count
    if (attacker != -1 && (!kill->attackerTeam || kill->attackerTeam != kill->victimTeam)) {
        kill->streak = ++streaks[attacker];
    }
    KF_Count(kill);
}

static void KF_Color(const vec4_t from, float alpha, vec4_t to)
{
    VectorCopy(from, to);
    to[3] = from[3] * alpha;
}

static float KF_NameWidth(const char *name)
{
    return Q_min(SB_TextWidth(&sbText, name, KF_PIXELS), KF_NAME_MAX);
}

static void KF_DrawKill(const kill_t *kill, float right, float y, qboolean own, float alpha)
{
    static const vec4_t back      = {0.03f, 0.035f, 0.04f, 0.74f};
    static const vec4_t backDied  = {0.26f, 0.03f, 0.03f, 0.80f};
    static const vec4_t red       = {0.93f, 0.13f, 0.13f, 1.0f};
    static const vec4_t gold      = {1.0f, 0.78f, 0.28f, 1.0f};
    static const vec4_t orange    = {1.0f, 0.47f, 0.08f, 1.0f};
    static const vec4_t dark      = {0.10f, 0.05f, 0.02f, 1.0f};
    static const vec4_t white     = {0.96f, 0.96f, 0.94f, 1.0f};
    const char         *streak    = va("%i", kill->streak);
    const qboolean      gun       = (qboolean)(kill->icon && Q_stricmp(kill->icon, SB_ART "craneo"));
    const float         iconWidth = !kill->icon ? 0.0f : kill->grenade ? 46.0f : gun ? 62.0f : 26.0f;
    const float         first     = kill->attacker == -1 ? 0.0f : KF_NameWidth(kill->attackerName) + 10.0f;
    const float         chip      = kill->streak < 2 ? 0.0f : SB_TextWidth(&sbTitle, streak, 19.0f) + 30.0f;
    const float         second    = KF_NameWidth(kill->victimName);
    const float         width     = first + chip + iconWidth + (kill->head ? 30.0f : 0.0f) + 10.0f + second + 24.0f;
    const float         middle    = y + KF_HEIGHT * 0.5f;
    float               x         = right - width;
    vec4_t              color;

    KF_Color(own && kill->victim == cg.snap->ps.clientNum ? backDied : back, alpha, color);
    SB_Frame(SB_ART "relleno", x, y, width, KF_HEIGHT, 6.0f, color);
    if (own || kill->grenade) {
        KF_Color(own ? red : orange, alpha, color);
        SB_Frame(SB_ART "borde", x, y, width, KF_HEIGHT, 6.0f, color);
        SB_Frame(SB_ART "borde", x - 1.0f, y - 1.0f, width + 2.0f, KF_HEIGHT + 2.0f, 7.0f, color);
    }

    x += 12.0f;
    if (kill->attacker != -1) {
        KF_Color(kfTeam[kill->attackerTeam], alpha, color);
        SB_TextFit(&sbText, kill->attackerName, x, middle, KF_PIXELS, KF_NAME_MAX + 1.0f, color);
        x += first;
    }
    if (chip) {
        KF_Color(gold, alpha, color);
        SB_Icon(SB_ART "racha", x + 9.0f, middle - 1.0f, 21.0f, color);
        SB_Text(&sbTitle, streak, x + 21.0f, middle, 19.0f, SB_LEFT, color);
        x += chip;
    }

    KF_Color(white, alpha, color);
    if (kill->grenade) {
        KF_Color(orange, alpha, color);
        SB_Icon(SB_ART "explosion", x + 23.0f, middle, 48.0f, color);
        KF_Color(dark, alpha, color);
        SB_Icon(SB_ART "granada", x + 23.0f, middle, 25.0f, color);
    } else if (gun) {
        SB_Pic(kill->icon, x, middle - 15.5f, 62.0f, 31.0f, color);
    } else if (kill->icon) {
        SB_Icon(kill->icon, x + 13.0f, middle, 22.0f, color);
    }
    x += iconWidth;
    if (kill->head) {
        KF_Color(white, alpha, color);
        SB_Icon(SB_ART "cabeza", x + 17.0f, middle, 23.0f, color);
        x += 30.0f;
    }
    KF_Color(kfTeam[kill->victimTeam], alpha, color);
    SB_TextFit(&sbText, kill->victimName, x + 10.0f, middle, KF_PIXELS, KF_NAME_MAX + 1.0f, color);
}

void CG_DrawKillFeed(void)
{
    int   followed;
    int   i, row = 0;
    float right, top;

    if (!CG_KillFeedEnabled() || cg.showScores || (cg.snap->ps.pm_flags & (PMF_NO_HUD | PMF_INTERMISSION))) {
        return;
    }

    SB_BeginDraw();
    right    = cgs.glconfig.vidWidth / sbScale - 18.0f;
    top      = CG_SpectatorHudShown() ? CG_SpectatorBarBottom() + 14.0f : KF_TOP;
    followed = (cg.snap->ps.pm_flags & PMF_CAMERA_VIEW) ? cg.snap->ps.stats[STAT_INFOCLIENT] : -1;

    if (!cgi.HUD_Begin(
            HUD_KILLS,
            (right - KF_AREA_WIDTH) * sbScale,
            (top - KF_HEIGHT * 0.5f) * sbScale,
            KF_AREA_WIDTH * sbScale,
            KF_PITCH * KF_MAX * sbScale
        )) {
        return;
    }

    for (i = 0; i < numKills; i++) {
        const kill_t  *kill = &kills[i];
        const int      age  = cg.time - kill->time;
        const int      self = cg.snap->ps.clientNum;
        const qboolean own  = (qboolean)(kill->victim != -1
                                        && (kill->attacker == self || kill->victim == self
                                            || (followed != -1 && (kill->attacker == followed || kill->victim == followed))));

        if (age < 0 || age >= KF_TIME) {
            continue;
        }
        KF_DrawKill(kill, right, top + KF_PITCH * row++, own, age > KF_TIME - KF_FADE ? (float)(KF_TIME - age) / KF_FADE : 1.0f);
    }

    cgi.HUD_End();
}
