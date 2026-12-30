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
// Notices of what happens on the server: who comes and goes, votes, warnings and the connection.
// They say the same as the messages of the game, but they do not fill the chat.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_hud.h"
#include "cl_notices.h"

#define NOTICE_MAX    4
#define NOTICE_TIME   5500
#define NOTICE_LONG   9000 // for the warnings
#define NOTICE_FADE   450
#define NOTICE_GROUP  6000 // the players that come within this time share a notice
#define NOTICE_WIDTH  500.0f
#define NOTICE_HEIGHT 36.0f
#define NOTICE_PITCH  41.0f
#define NOTICE_PIXELS 18.0f

typedef struct {
    int  kind;
    int  start;
    int  count; // players, or times that it was repeated
    char name[64];
    char text[NOTICE_TEXT];
} notice_t;

static notice_t     notices[NOTICE_MAX]; // the oldest one first
static int          numNotices;
static noticePast_t past[NOTICE_HISTORY];
static int          numPast; // since the beginning

static int      lostTime;     // when the server stopped answering, or 0
static int      highPingTime; // since when, or 0
static int      highPingTold;

static const vec4_t noticeColors[NOTICE_NUM_KINDS] = {
    {0.80f, 0.78f, 0.72f, 1.0f},
    {0.48f, 0.78f, 0.42f, 1.0f},
    {0.60f, 0.58f, 0.55f, 1.0f},
    {0.45f, 0.66f, 0.92f, 1.0f},
    {0.92f, 0.42f, 0.36f, 1.0f},
    {0.94f, 0.72f, 0.27f, 1.0f},
    {0.72f, 0.60f, 0.90f, 1.0f},
    {0.98f, 0.52f, 0.16f, 1.0f},
    {0.94f, 0.94f, 0.91f, 1.0f}
};

// What follows the name of a player. own is said to the player who did it
static const struct {
    const char *words;
    int         kind;
    const char *text;
    const char *own;
} nameRules[] = {
    {" has entered the battle",       NOTICE_ENTER,   "%s entr\xF3 a la partida",       "Entraste a la partida"          },
    {" is preparing for deployment",  NOTICE_ENTER,   "%s se est\xE1 conectando",       "Conectando"                     },
    {" has left the battle",          NOTICE_LEAVE,   "%s sali\xF3 de la partida",      "Saliste de la partida"          },
    {" disconnected",                 NOTICE_LEAVE,   "%s sali\xF3 de la partida",      "Saliste de la partida"          },
    {" timed out",                    NOTICE_LEAVE,   "%s perdi\xF3 la conexi\xF3n",    "Perdiste la conexi\xF3n"        },
    {" has joined the Allies",        NOTICE_ALLIES,  "%s va con los Aliados",          "Vas con los Aliados"            },
    {" has joined the Axis",          NOTICE_AXIS,    "%s va con el Eje",               "Vas con el Eje"                 },
    {" called a vote",                NOTICE_VOTE,    "%s propuso una votaci\xF3n",     "Propusiste una votaci\xF3n"     },
    {" was kicked",                   NOTICE_WARNING, "El servidor expuls\xF3 a %s",    "El servidor te expuls\xF3"      },
    {" was banned",                   NOTICE_WARNING, "El servidor bloque\xF3 a %s",    "El servidor te bloque\xF3"      },
    {" is not a valid player name to kick", NOTICE_VOTE, "%s no est\xE1 en la partida", "No puedes expulsarte"      },
    {" was removed from the server",  NOTICE_WARNING, "El servidor sac\xF3 a %s por eliminar compa\xF1" "eros",
     "El servidor te sac\xF3 por eliminar compa\xF1" "eros"                                                           },
};

// Begin with these words. %s is what comes after them
static const struct {
    const char *words;
    int         kind;
    const char *text; // NULL to leave it out
} textRules[] = {
    {"You killed yourself",                                NOTICE_INFO,    NULL                                                 },
    {"You killed ",                                        NOTICE_EVENT,   "Eliminaste a %s"                                    },
    {"Allies win!",                                        NOTICE_ALLIES,  "Ganaron los Aliados"                                },
    {"Axis win!",                                          NOTICE_AXIS,    "Gan\xF3 el Eje"                                      },
    {"It's a draw!",                                       NOTICE_EVENT,   "Empate"                                             },
    {"A Bomb is Still Set!",                               NOTICE_EVENT,   "Todav\xED" "a hay una bomba puesta"                  },
    {"Vote Passed: ",                                      NOTICE_VOTE,    "Votaci\xF3n aprobada: %s"                           },
    {"Vote Failed: ",                                      NOTICE_VOTE,    "Votaci\xF3n rechazada: %s"                          },
    {"Vote cast.",                                         NOTICE_VOTE,    "Tu voto qued\xF3 registrado"                        },
    {"Vote already cast.",                                 NOTICE_VOTE,    "Ya votaste"                                         },
    {"No vote in progress.",                               NOTICE_VOTE,    "No hay ninguna votaci\xF3n"                         },
    {"A vote is already in progress.",                     NOTICE_VOTE,    "Ya hay una votaci\xF3n en curso"                    },
    {"Voting not allowed here.",                           NOTICE_WARNING, "Este servidor no permite votaciones"                },
    {"That team is full",                                  NOTICE_WARNING, "Ese equipo est\xE1 lleno"                           },
    {"That weapon is currently banned",                    NOTICE_WARNING, "El servidor no permite esa arma"                    },
    {"Will switch to new weapon next time you respawn",    NOTICE_INFO,    "Tendr\xE1s el arma nueva cuando vuelvas a aparecer"  },
    {"Text chat is disabled on this server",               NOTICE_WARNING, "Este servidor no permite el chat"                   },
    {"Can not change teams again for another ",            NOTICE_WARNING, "Para cambiar de equipo espera %s"                   },
    {"You will be kicked for inactivity in ",              NOTICE_WARNING, "El servidor te expulsar\xE1 por inactividad en %s"   },
    {"You will be moved to spectator for inactivity in ",  NOTICE_WARNING, "Pasar\xE1s a espectador por inactividad en %s"       },
};

static cvar_t *Notices_Cvar(void)
{
    return Cvar_Get("ui_notices", "1", CVAR_ARCHIVE);
}

qboolean Notices_Active(void)
{
    return (qboolean)(clc.state == CA_ACTIVE && Notices_Cvar()->integer
                      && atoi(Info_ValueForKey(CL_ConfigString(CS_SERVERINFO), "g_gametype")) > 0);
}

int Notices_NumPast(void)
{
    return Q_min(numPast, NOTICE_HISTORY);
}

const noticePast_t *Notices_Past(int index)
{
    return &past[(numPast - 1 - index) % NOTICE_HISTORY];
}

const float *Notices_Color(int kind)
{
    return noticeColors[kind];
}

static void Notices_Remember(int kind, const char *text)
{
    noticePast_t *entry = &past[numPast++ % NOTICE_HISTORY];
    qtime_t       now;

    Com_RealTime(&now);
    entry->kind   = kind;
    entry->hour   = now.tm_hour;
    entry->minute = now.tm_min;
    Q_strncpyz(entry->text, text, sizeof(entry->text));
}

static int Notices_Length(const notice_t *notice)
{
    return notice->kind == NOTICE_WARNING ? NOTICE_LONG : NOTICE_TIME;
}

static void Notices_Remove(int index)
{
    numNotices--;
    memmove(&notices[index], &notices[index + 1], sizeof(notices[0]) * (numNotices - index));
}

static void Notices_AddNamed(int kind, const char *name, const char *text)
{
    notice_t *notice;

    for (int i = 0; i < numNotices; i++) {
        notice = &notices[i];

        if (*name && !strcmp(notice->name, name)) {
            if (notice->kind == NOTICE_LEAVE && kind == NOTICE_LEAVE) {
                return; // the server says it in two ways
            }
            if (notice->kind == NOTICE_ENTER && notice->count == 1 && kind != NOTICE_LEAVE) {
                // the last thing that the player did replaces it
                Notices_Remember(kind, text);
                notice->kind  = kind;
                notice->start = cls.realtime - NOTICE_FADE;
                Q_strncpyz(notice->text, text, sizeof(notice->text));
                return;
            }
        }
    }

    Notices_Remember(kind, text);
    notice = numNotices ? &notices[numNotices - 1] : NULL;

    if (notice && notice->kind == kind && cls.realtime - notice->start < NOTICE_GROUP) {
        if (*name && *notice->name && (kind == NOTICE_ENTER || kind == NOTICE_LEAVE)) {
            notice->count++;
            notice->start = cls.realtime - NOTICE_FADE;
            Com_sprintf(
                notice->text,
                sizeof(notice->text),
                kind == NOTICE_ENTER ? "%i jugadores entraron a la partida" : "%i jugadores salieron de la partida",
                notice->count
            );
            return;
        }
        if (!strcmp(notice->text, text)) {
            notice->count++;
            notice->start = cls.realtime - NOTICE_FADE;
            return;
        }
    }

    if (numNotices == NOTICE_MAX) {
        Notices_Remove(0);
    }
    notice        = &notices[numNotices++];
    notice->kind  = kind;
    notice->start = cls.realtime;
    notice->count = 1;
    Q_strncpyz(notice->name, name, sizeof(notice->name));
    Q_strncpyz(notice->text, text, sizeof(notice->text));
}

void Notices_Add(int kind, const char *text)
{
    Notices_AddNamed(kind, "", text);
}

static void Notices_Clean(const char *text, char *out, size_t size)
{
    size_t length = 0;

    for (; *text && length < size - 1; text++) {
        if ((unsigned char)*text >= ' ') {
            out[length++] = *text;
        } else if (length && out[length - 1] != ' ') {
            out[length++] = ' ';
        }
    }
    while (length && out[length - 1] == ' ') {
        length--;
    }
    out[length] = 0;
}

void Notices_Chat(const char *text)
{
    char clean[NOTICE_TEXT];

    Notices_Clean(text, clean, sizeof(clean));
    if (*clean) {
        Notices_Remember(NOTICE_CHAT, clean);
    }
}

qboolean Notices_Print(const char *message, qboolean colored)
{
    char text[NOTICE_TEXT];
    char line[NOTICE_TEXT];

    if (!Notices_Active()) {
        return qfalse;
    }

    Notices_Clean(message, text, sizeof(text));
    if (!*text) {
        return colored;
    }

    for (size_t i = 0; i < ARRAY_LEN(nameRules); i++) {
        const size_t length = strlen(nameRules[i].words);
        char        *found  = NULL;
        const char  *rest;
        char         name[64];

        // the last one, as the name can have anything
        for (char *next = strstr(text, nameRules[i].words); next; next = strstr(next + 1, nameRules[i].words)) {
            found = next;
        }
        if (!found || found == text) {
            continue;
        }
        rest = found + length;
        // without color it can also be a line for the console
        if (*rest && strcmp(rest, ".") && (!colored || nameRules[i].kind != NOTICE_WARNING)) {
            continue;
        }

        Q_strncpyz(name, text, Q_min(sizeof(name), (size_t)(found - text) + 1));
        if (!strcmp(name, Cvar_VariableString("name"))) {
            Q_strncpyz(line, nameRules[i].own, sizeof(line));
        } else {
            Com_sprintf(line, sizeof(line), nameRules[i].text, name);
        }
        if (!strncmp(rest, " for ", 5) && strncmp(rest, " for killing too many", 21)) {
            Q_strcat(line, sizeof(line), ": ");
            Q_strcat(line, sizeof(line), rest + 5);
        }
        Notices_AddNamed(nameRules[i].kind, name, line);
        return colored;
    }

    if (!colored) {
        return qfalse;
    }

    for (size_t i = 0; i < ARRAY_LEN(textRules); i++) {
        const size_t length = strlen(textRules[i].words);

        if (strncmp(text, textRules[i].words, length)) {
            continue;
        }
        if (textRules[i].text) {
            char  rest[NOTICE_TEXT];
            char *seconds;

            Q_strncpyz(rest, text + length, sizeof(rest));
            seconds = strstr(rest, " seconds");
            if (seconds) {
                Q_strncpyz(seconds, " segundos", sizeof(rest) - (seconds - rest));
            }
            if (strstr(textRules[i].text, "%s")) {
                Com_sprintf(line, sizeof(line), textRules[i].text, rest);
            } else {
                Q_strncpyz(line, textRules[i].text, sizeof(line));
            }
            Notices_Add(textRules[i].kind, line);
        }
        return qtrue;
    }

    // whatever else the server says, as it is
    Notices_Add(strstr(text, "Warning") || strstr(text, "team kill") ? NOTICE_WARNING : NOTICE_INFO, text);
    return qtrue;
}

void Notices_DrawIcon(int kind, float x, float y, float size)
{
    static const vec4_t white = {1.0f, 1.0f, 1.0f, 1.0f};

    switch (kind) {
    case NOTICE_ALLIES:
        Ovl_Pic(OVL_ART "redondel-aliados", x - size * 0.5f, y - size * 0.5f, size, size, white);
        break;
    case NOTICE_AXIS:
        Ovl_Pic(OVL_ART "redondel-eje", x - size * 0.5f, y - size * 0.5f, size, size, white);
        break;
    case NOTICE_ENTER:
    case NOTICE_LEAVE:
        Ovl_Pic(OVL_ART "cabeza", x - size * 0.5f, y - size * 0.5f, size, size, noticeColors[kind]);
        break;
    case NOTICE_EVENT:
        Ovl_Pic(OVL_ART "estrella", x - size * 0.5f, y - size * 0.5f, size, size, noticeColors[kind]);
        break;
    default:
        Ovl_Text(
            kind == NOTICE_WARNING ? "!" : kind == NOTICE_VOTE ? "?" : kind == NOTICE_CHAT ? "\xBB" : "i",
            x,
            y,
            size,
            0.5f,
            noticeColors[kind],
            qtrue
        );
        break;
    }
}

static void Notices_DrawRow(const notice_t *notice, float x, float y)
{
    const int    age    = cls.realtime - notice->start;
    const int    left   = Notices_Length(notice) - age;
    const float  shown  = Q_clamp_float(Q_min(age, left) / (float)NOTICE_FADE, 0.0f, 1.0f);
    const float *color  = noticeColors[notice->kind];
    const vec4_t back   = {0.04f, 0.045f, 0.05f, 0.74f * shown};
    const vec4_t edge   = {color[0], color[1], color[2], shown};
    const vec4_t bright = {0.95f, 0.95f, 0.92f, shown};
    const char  *text   = notice->text;
    float        width;

    if (notice->count > 1 && notice->kind != NOTICE_ENTER && notice->kind != NOTICE_LEAVE) {
        text = va("%s  x%i", notice->text, notice->count);
    }

    x -= (1.0f - shown) * 30.0f * (age < NOTICE_FADE);
    width = Q_min(Ovl_TextWidth(text, NOTICE_PIXELS) + 60.0f, NOTICE_WIDTH);
    Ovl_Box(x, y, width, NOTICE_HEIGHT, back);
    Ovl_Box(x, y, 3.0f, NOTICE_HEIGHT, edge);
    if (shown > 0.5f) {
        Notices_DrawIcon(notice->kind, x + 24.0f, y + NOTICE_HEIGHT * 0.5f, 22.0f);
    }
    Ovl_TextFit(text, x + 44.0f, y + NOTICE_HEIGHT * 0.5f, NOTICE_PIXELS, NOTICE_WIDTH - 60.0f, bright);
}

// The messages of the game do not say anything about this
static void Notices_WatchConnection(void)
{
    const int quiet = cls.realtime - clc.lastPacketTime;

    if (com_sv_running->integer || clc.demoplaying) {
        lostTime = highPingTime = 0;
        return;
    }

    if (quiet > 1500) {
        lostTime = clc.lastPacketTime;
    } else if (lostTime) {
        lostTime = 0;
        Notices_Add(NOTICE_INFO, "La conexi\xF3n volvi\xF3");
    }

    if (cl.snap.ping < 250 || cl.snap.ping >= 999 || lostTime) {
        highPingTime = 0;
    } else if (!highPingTime) {
        highPingTime = cls.realtime;
    } else if (cls.realtime - highPingTime > 6000 && (!highPingTold || cls.realtime - highPingTold > 60000)) {
        highPingTold = cls.realtime;
        Notices_Add(NOTICE_WARNING, va("Tu conexi\xF3n est\xE1 lenta: %i ms de ping", cl.snap.ping));
    }
}

void Notices_Draw(void)
{
    const float scale = Ovl_Scale();
    const float x     = 18.0f;
    const float top   = UI_GetObjectivesTop() / scale + 4.0f;
    float       y     = top;

    if (!Notices_Active()) {
        numNotices = 0;
        lostTime   = 0;
        return;
    }

    Notices_WatchConnection();
    for (int i = numNotices - 1; i >= 0; i--) {
        if (cls.realtime - notices[i].start >= Notices_Length(&notices[i])) {
            Notices_Remove(i);
        }
    }

    if (!HUD_Begin(HUD_MESSAGES, x * scale, top * scale, NOTICE_WIDTH * scale, NOTICE_PITCH * NOTICE_MAX * scale)) {
        return;
    }
    if (lostTime) {
        notice_t notice;

        notice.kind  = NOTICE_WARNING;
        notice.start = cls.realtime - 1000;
        notice.count = 1;
        Com_sprintf(
            notice.text,
            sizeof(notice.text),
            "El servidor no responde hace %i segundos",
            (cls.realtime - lostTime) / 1000
        );
        Notices_DrawRow(&notice, x, y);
        y += NOTICE_PITCH;
    }
    for (int i = lostTime && numNotices == NOTICE_MAX ? 1 : 0; i < numNotices; i++) {
        Notices_DrawRow(&notices[i], x, y);
        y += NOTICE_PITCH;
    }
    HUD_End();
}
