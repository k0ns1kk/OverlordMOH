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
// Kills of the spectator view: who, with what and to whom.
// The base game only sends a sentence, its words tell the kind of weapon.

#include "cg_modern_ui.h"

#define KF_MAX    6
#define KF_TIME   7000
#define KF_FADE   600
#define KF_HEIGHT 32.0f
#define KF_PITCH  37.0f
#define KF_PIXELS 18.0f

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
} kill_t;

static kill_t kills[KF_MAX]; // the last one first
static int    numKills;

static const vec4_t kfTeam[3] = {
    {0.92f, 0.90f, 0.84f, 1.0f},
    {0.55f, 0.77f, 1.0f, 1.0f},
    {1.0f, 0.55f, 0.50f, 1.0f}
};

void CG_ResetKillFeed(void)
{
    numKills = 0;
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

// text is the sentence without the name of the victim. attacker is -1 if it names nobody else
void KF_Add(int victim, int attacker, const char *text)
{
    char    rest[256];
    char   *name;
    kill_t *kill = &kills[0];

    memmove(&kills[1], &kills[0], sizeof(kills[0]) * (KF_MAX - 1));
    numKills = Q_min(numKills + 1, KF_MAX);
    memset(kill, 0, sizeof(*kill));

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
    kill->head         = (qboolean)(strstr(rest, "in the head") || strstr(rest, "in the helmet"));
    Q_strncpyz(kill->victimName, cg.clientinfo[victim].name, sizeof(kill->victimName));
}

static void KF_Color(const vec4_t from, float alpha, vec4_t to)
{
    VectorCopy(from, to);
    to[3] = from[3] * alpha;
}

void KF_Draw(float right, float top, int followed)
{
    static const vec4_t back  = {0.03f, 0.035f, 0.04f, 0.72f};
    static const vec4_t gold  = {0.98f, 0.80f, 0.36f, 0.95f};
    static const vec4_t white = {0.96f, 0.96f, 0.94f, 1.0f};
    int                 i, row = 0;

    for (i = 0; i < numKills; i++) {
        const kill_t  *kill   = &kills[i];
        const int      age    = cg.time - kill->time;
        const float    alpha  = age > KF_TIME - KF_FADE ? (float)(KF_TIME - age) / KF_FADE : 1.0f;
        const qboolean gun    = (qboolean)Q_stricmp(kill->icon, SB_ART "craneo");
        const float    icon   = gun ? 62.0f : 26.0f;
        const float    first  = kill->attacker == -1 ? 0.0f : SB_TextWidth(&sbText, kill->attackerName, KF_PIXELS) + 10.0f;
        const float    second = SB_TextWidth(&sbText, kill->victimName, KF_PIXELS);
        const float    width  = first + icon + (kill->head ? 30.0f : 0.0f) + 10.0f + second + 24.0f;
        const float    y      = top + row * KF_PITCH;
        const float    middle = y + KF_HEIGHT * 0.5f;
        float          x      = right - width;
        vec4_t         color;

        if (age < 0 || age >= KF_TIME) {
            continue;
        }
        row++;

        KF_Color(back, alpha, color);
        SB_Frame(SB_ART "relleno", x, y, width, KF_HEIGHT, 6.0f, color);
        if (followed != -1 && (kill->attacker == followed || kill->victim == followed)) {
            KF_Color(gold, alpha, color);
            SB_Frame(SB_ART "borde", x, y, width, KF_HEIGHT, 6.0f, color);
        }

        x += 12.0f;
        if (kill->attacker != -1) {
            KF_Color(kfTeam[kill->attackerTeam], alpha, color);
            SB_Text(&sbText, kill->attackerName, x, middle, KF_PIXELS, SB_LEFT, color);
            x += first;
        }
        KF_Color(white, alpha, color);
        if (gun) {
            SB_Pic(kill->icon, x, middle - 15.5f, 62.0f, 31.0f, color);
        } else {
            SB_Icon(kill->icon, x + 13.0f, middle, 22.0f, color);
        }
        x += icon;
        if (kill->head) {
            SB_Icon(SB_ART "cabeza", x + 17.0f, middle, 23.0f, color);
            x += 30.0f;
        }
        KF_Color(kfTeam[kill->victimTeam], alpha, color);
        SB_Text(&sbText, kill->victimName, x + 10.0f, middle, KF_PIXELS, SB_LEFT, color);
    }
}
