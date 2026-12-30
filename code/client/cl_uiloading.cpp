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
// Loading screen. The progress comes from the time that each step took the last time the map was loaded.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_uimainmenu.h"
#include "cl_serverlist.h"
#include "cl_uiloading.h"

#define MAX_LOAD_STEPS 6000
#define LOADING_LEFT   76.0f

static const vec4_t loadWhite = {0.96f, 0.95f, 0.91f, 1.0f};
static const vec4_t loadCream = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t loadGray  = {0.76f, 0.74f, 0.70f, 1.0f};
static const vec4_t loadGold  = {0.94f, 0.72f, 0.27f, 1.0f};
static const vec4_t loadBlack = {0.05f, 0.04f, 0.03f, 1.0f};
static const vec4_t loadTrack = {1.0f, 1.0f, 1.0f, 0.18f};
static const vec4_t loadFull  = {1.0f, 1.0f, 1.0f, 1.0f};
static const vec4_t loadPanel = {1.0f, 1.0f, 1.0f, 0.90f};

typedef struct {
    unsigned int name;
    int          time;
} loadStep_t;

static loadStep_t  steps[MAX_LOAD_STEPS]; // of this load
static int         numSteps;
static loadStep_t  lastSteps[MAX_LOAD_STEPS]; // of the last one
static int         numLastSteps;
static int         lastTotal;
static int         nextStep;
static int         startTime;
static float       progress; // 0 to 1
static qboolean    canDraw = qtrue;
static qboolean    known;    // there is something to measure the progress with
static char        stage;    // kind of the resource that was loaded last
static char        loadMap[MAX_QPATH];
static char        loadFile[MAX_QPATH];

static const struct {
    const char *file;
    const char *image;
    const char *allies;
    const char *axis;
} loadMaps[] = {
    {"dm/mohdm1", "mohdm1", NULL, NULL},
    {"dm/mohdm2", "mohdm2", NULL, NULL},
    {"dm/mohdm3", "mohdm3", NULL, NULL},
    {"dm/mohdm4", "mohdm4", NULL, NULL},
    {"dm/mohdm5", "mohdm5", NULL, NULL},
    {"dm/mohdm6", "mohdm6", NULL, NULL},
    {"dm/mohdm7", "mohdm7", NULL, NULL},
    {"obj/obj_team1", "objdm1", "Encontrar y destruir el ca\xF1\xF3n Flak 88", "Defender el ca\xF1\xF3n Flak 88"},
    {"obj/obj_team2",
     "objdm2",
     "Destruir la sala de control y el cohete V2",
     "Defender la sala de control y el cohete V2"},
    {"obj/obj_team3",
     "objdm5",
     "Abrir paso en la playa y destruir los dos ca\xF1ones de 15 cm",
     "Impedir que los Aliados tomen la playa"},
    {"obj/obj_team4",
     "objdm4",
     "Defender el puente",
     "Poner un explosivo bajo el puente y destruirlo"},
};

static qboolean Loading_Modern(qboolean loading);

static int Loading_FindMap(void)
{
    for (size_t i = 0; i < ARRAY_LEN(loadMaps); i++) {
        if (!Q_stricmp(loadMaps[i].file, loadMap)) {
            return i;
        }
    }
    return -1;
}

// The name of the image is also the one of its shader
static const char *Loading_ImageShader(int index)
{
    return loadMaps[index].image;
}

// The screen is drawn while the renderer reads other shaders, and it can only read one at a time:
// everything that is going to be drawn has to be ready before
static void Loading_Register(void)
{
    static const char *const art[] = {
        "panel",
        "redondel-aliados",
        "redondel-eje",
        "menu-cielo",
        "menu-humo",
        "menu-lejos",
        "menu-cerca",
        "bruma",
        "sombra",
    };
    const int map = Loading_FindMap();

    for (size_t i = 0; i < ARRAY_LEN(art); i++) {
        re.RegisterShaderNoMip(va(OVL_ART "%s", art[i]));
    }
    Ovl_TextWidth("a", 20.0f);
    Ovl_TextWidth("a", 20.0f, qtrue);
    if (map >= 0) {
        re.RegisterShaderNoMip(Loading_ImageShader(map));
    }
}

qboolean Loading_CanDraw(void)
{
    return canDraw;
}

static unsigned int Loading_Hash(const char *name)
{
    unsigned int hash = 2166136261u;

    for (; *name; name++) {
        hash = (hash ^ (unsigned char)tolower(*name)) * 16777619u;
    }
    return hash;
}

// Loading a map of a server in this computer takes other steps than joining another one
static void Loading_ReadLast(void)
{
    char *buffer;
    char *text;

    numLastSteps = 0;
    lastTotal    = 0;
    if (FS_ReadFile(loadFile, (void **)&buffer) <= 0) {
        return;
    }

    text = buffer;
    while (numLastSteps < MAX_LOAD_STEPS) {
        const char *token = COM_ParseExt(&text, qtrue);

        if (!*token) {
            break;
        }
        lastSteps[numLastSteps].name = strtoul(token, NULL, 16);
        lastSteps[numLastSteps].time = atoi(COM_ParseExt(&text, qfalse));
        lastTotal                    = Q_max(lastTotal, lastSteps[numLastSteps].time);
        numLastSteps++;
    }
    FS_FreeFile(buffer);
}

void Loading_Begin(const char *map)
{
    char name[MAX_QPATH];

    Q_strncpyz(loadMap, map, sizeof(loadMap));
    Q_strncpyz(name, map, sizeof(name));
    for (char *c = name; *c; c++) {
        if (!isalnum((unsigned char)*c) && *c != '_' && *c != '-') {
            *c = '_';
        }
    }
    Com_sprintf(loadFile, sizeof(loadFile), "cargas/%.40s_%s.txt", name, com_sv_running->integer ? "local" : "red");

    Loading_ReadLast();
    numSteps  = 0;
    nextStep  = 0;
    startTime = Sys_Milliseconds();
    progress  = 0.0f;
    stage     = 0;
    known     = (qboolean)(lastTotal > 0);
    canDraw   = qtrue;
    if (Loading_Modern(qtrue)) {
        Loading_Register();
    }
}

void Loading_Step(const char *resource, float estimate)
{
    const unsigned int name = Loading_Hash(resource);

    // RE_BeginRegistration, from its first step to its last one
    if (!strcmp(resource, "*123")) {
        canDraw = qfalse;
    } else if (!strcmp(resource, "*124")) {
        canDraw = qtrue;
        if (Loading_Modern(qtrue)) {
            Loading_Register();
        }
    }

    stage = *resource;
    if (numSteps < MAX_LOAD_STEPS) {
        steps[numSteps].name = name;
        steps[numSteps].time = Sys_Milliseconds() - startTime;
        numSteps++;
    }

    if (lastTotal > 0) {
        // The order is almost always the same, what was already loaded is skipped
        for (int i = nextStep; i < numLastSteps; i++) {
            if (lastSteps[i].name == name) {
                nextStep = i + 1;
                progress = Q_max(progress, (float)lastSteps[i].time / lastTotal);
                break;
            }
        }
    } else if (estimate > 0.0f) {
        // The first time, the times that come with the map
        known    = qtrue;
        progress = Q_max(progress, Q_min(estimate, 1.0f));
    }
}

void Loading_End(void)
{
    const int    time = Sys_Milliseconds() - startTime;
    fileHandle_t file;

    if (!numSteps) {
        return;
    }

    if (developer->integer) {
        float worst = 0.0f;
        int   next  = 0;

        for (int i = 0; i < numSteps && lastTotal; i++) {
            for (int j = next; j < numLastSteps; j++) {
                if (lastSteps[j].name == steps[i].name) {
                    next  = j + 1;
                    worst = Q_max(worst, fabs((float)lastSteps[j].time / lastTotal - (float)steps[i].time / Q_max(time, 1)));
                    break;
                }
            }
        }
        Com_Printf("carga: %s, %i ms, %i pasos, diferencia mayor %.0f%%\n", loadFile, time, numSteps, worst * 100.0f);
    }

    progress = 1.0f;
    known    = qtrue;
    file     = FS_FOpenFileWrite(loadFile);
    if (file) {
        for (int i = 0; i < numSteps; i++) {
            FS_Printf(file, "%08x %i\n", steps[i].name, steps[i].time);
        }
        FS_FCloseFile(file);
    }
    numSteps = 0;
}

// What the server says, or the own settings when it is in this computer
static const char *Loading_ServerValue(const char *key, const char *cvar)
{
    if (com_sv_running->integer) {
        return cvar ? Cvar_VariableString(cvar) : "";
    }
    return Info_ValueForKey(cl.gameState.stringData + cl.gameState.stringOffsets[CS_SERVERINFO], key);
}

static void Loading_DrawImage(const char *name)
{
    const float     width  = Ovl_Width();
    const float     drift  = 1.09f + 0.05f * Q_min((Sys_Milliseconds() - startTime) / 20000.0f, 1.0f);
    const float     shape  = width / 941.0f * 3.0f / 4.0f; // the images are 4:3
    const float     tall   = (shape > 1.0f ? 1.0f / shape : 1.0f) / drift;
    const float     wide   = (shape < 1.0f ? shape : 1.0f) / drift;
    const qhandle_t shader = re.RegisterShaderNoMip(name);

    re.SetColor(loadFull);
    re.DrawStretchPic(
        0, 0, uid.vidWidth, uid.vidHeight, 0.5f - wide * 0.5f, 0.5f - tall * 0.5f, 0.5f + wide * 0.5f, 0.5f + tall * 0.5f, shader
    );
}

static void Loading_DrawTeam(const char *icon, const char *name, const char *text, float x, float y)
{
    Ovl_Pic(va(OVL_ART "%s", icon), x, y, 48.0f, 48.0f, loadFull);
    Ovl_Text(name, x + 64.0f, y + 10.0f, 21.0f, 0.0f, loadCream, qtrue);
    Ovl_TextFit(text, x + 64.0f, y + 37.0f, 20.0f, Ovl_Width() - x - 140.0f, loadWhite);
}

// Three lines of the server. The next ones belong to the first when they do not begin with a dash
static const char *Loading_ServerObjective(const char *team)
{
    static char text[2][256];
    static int  turn;
    char       *out = text[turn ^= 1];

    out[0] = 0;
    for (int i = 1; i <= 3; i++) {
        const char *line = Loading_ServerValue(va("g_obj_%stext%i", team, i), NULL);

        while (*line == ' ' || *line == '-') {
            line++;
        }
        if (*line) {
            Q_strcat(out, sizeof(text[0]), *out ? " " : "");
            Q_strcat(out, sizeof(text[0]), line);
        }
    }
    return out;
}

const char *UI_TeamObjective(qboolean allies)
{
    Q_strncpyz(loadMap, Loading_ServerValue("mapname", "mapname"), sizeof(loadMap));

    const int map = Loading_FindMap();

    if (map >= 0 && loadMaps[map].allies) {
        return allies ? loadMaps[map].allies : loadMaps[map].axis;
    }
    return Loading_ServerObjective(allies ? "allied" : "axis");
}

static const char *Loading_ModeHelp(int gametype)
{
    switch (gametype) {
    case 1:
        return "Cada jugador por su cuenta: gana quien consigue m\xE1s bajas.";
    case 2:
        return "Gana el equipo que consigue m\xE1s bajas.";
    case 3:
        return "Elimina al equipo contrario. Si caes, vuelves en la ronda siguiente.";
    default:
        return "Cumple el objetivo de tu equipo. Si caes, vuelves en la ronda siguiente.";
    }
}

static const char *Loading_Limits(void)
{
    static char text[96];
    const int   frags = atoi(Loading_ServerValue("fraglimit", "fraglimit"));
    const int   time  = atoi(Loading_ServerValue("timelimit", "timelimit"));

    text[0] = 0;
    if (frags > 0) {
        Q_strcat(text, sizeof(text), va("L\xEDmite de bajas: %i", frags));
    }
    if (time > 0) {
        Q_strcat(text, sizeof(text), va("%sTiempo: %i min", *text ? "     " : "", time));
    }
    return text;
}

static const char *Loading_Stage(void)
{
    if (clc.downloadName[0]) {
        return "Descargando";
    } else if (progress >= 1.0f) {
        return "Entrando a la partida";
    }

    switch (stage) {
    case 'n':
        return "Cargando texturas";
    case 'k':
        return "Cargando sonidos";
    case 'a':
    case 'b':
    case 'c':
    case 'd':
    case 'e':
    case 'g':
    case 'h':
    case 'l':
        return "Cargando modelos";
    default:
        return "Preparando el mapa";
    }
}

static void Loading_DrawBar(float y)
{
    const float width = Ovl_Width() - 2.0f * LOADING_LEFT;
    float       done  = progress;
    qboolean    sure  = known;

    if (clc.downloadName[0]) {
        sure = (qboolean)(clc.downloadSize > 0);
        done = sure ? Q_min((float)clc.downloadCount / clc.downloadSize, 1.0f) : 0.0f;
        Ovl_Text(
            va("Descargando %s", COM_SkipPath(clc.downloadName)), LOADING_LEFT, y - 26.0f, 20.0f, 0.0f, loadWhite
        );
    } else {
        Ovl_Text(Loading_Stage(), LOADING_LEFT, y - 26.0f, 20.0f, 0.0f, loadWhite);
    }

    Ovl_Box(LOADING_LEFT, y, width, 6.0f, loadTrack);
    if (sure) {
        Ovl_Box(LOADING_LEFT, y, width * done, 6.0f, loadGold);
        Ovl_Text(va("%i%%", (int)(done * 100.0f)), LOADING_LEFT + width, y - 26.0f, 24.0f, 1.0f, loadCream, qtrue);
    } else {
        // Nothing to compare with: it only shows that it is alive
        const float place = 0.5f - 0.5f * cos(Sys_Milliseconds() * 0.0015f);

        Ovl_Box(LOADING_LEFT + width * 0.85f * place, y, width * 0.15f, 6.0f, loadGold);
    }
}

static void Loading_DrawMap(void)
{
    static const vec4_t shade    = {0.0f, 0.0f, 0.0f, 0.92f};
    static const vec4_t dim      = {0.0f, 0.0f, 0.0f, 0.18f};
    const float         width    = Ovl_Width();
    const int           gametype = atoi(Loading_ServerValue("g_gametype", "g_gametype"));
    const char         *allies   = NULL;
    const char         *axis     = NULL;
    const int           map      = Loading_FindMap();
    const char         *mode;

    if (map >= 0) {
        allies = loadMaps[map].allies;
        axis   = loadMaps[map].axis;
        Loading_DrawImage(Loading_ImageShader(map));
        Ovl_Box(0.0f, 0.0f, width + 4.0f, 945.0f, dim);
        // Darker where the text is
        for (int i = 0; i < 40; i++) {
            const vec4_t band = {0.02f, 0.02f, 0.02f, 0.90f * sin((i + 1) / 40.0f * M_PI * 0.5f)};

            Ovl_Box(0.0f, 420.0f + i * 8.0f, width + 4.0f, 8.0f, band);
        }
        Ovl_Box(0.0f, 740.0f, width + 4.0f, 205.0f, shade);
    } else {
        UI_DrawMenuBackground();
    }

    if (!com_sv_running->integer) {
        char name[128];

        Q_strncpyz(name, Loading_ServerValue("sv_hostname", NULL), sizeof(name));
        Ovl_Frame(OVL_ART "panel", LOADING_LEFT - 24.0f, 34.0f, Ovl_TextWidth(name, 22.0f) + 48.0f, 50.0f, 18.0f, loadPanel);
        Ovl_Text(name, LOADING_LEFT, 59.0f, 22.0f, 0.0f, loadCream);
    }

    mode = gametype >= 1 && gametype <= 4 ? UI_ModeName(gametype) : "";
    Ovl_Text(mode, LOADING_LEFT, 588.0f, 24.0f, 0.0f, loadGold);
    Ovl_Text(UI_MapName(loadMap), LOADING_LEFT - 3.0f, 640.0f, 66.0f, 0.0f, loadWhite, qtrue);
    Ovl_Text(Loading_ModeHelp(gametype), LOADING_LEFT, 698.0f, 21.0f, 0.0f, loadGray);

    if (gametype == 4) {
        if (!allies) {
            allies = Loading_ServerObjective("allied");
            axis   = Loading_ServerObjective("axis");
        }
        if (*allies || *axis) {
            Loading_DrawTeam("redondel-aliados", "Aliados", allies, LOADING_LEFT, 738.0f);
            Loading_DrawTeam("redondel-eje", "Eje", axis, LOADING_LEFT + (width - 2.0f * LOADING_LEFT) * 0.5f, 738.0f);
        }
    } else {
        Ovl_Text(Loading_Limits(), LOADING_LEFT, 736.0f, 20.0f, 0.0f, loadCream);
    }
    Loading_DrawBar(868.0f);
}

static void Loading_DrawConnecting(void)
{
    const float    middle  = Ovl_Width() * 0.5f;
    // The place of the original button, which is still the one that answers
    const float    unit    = uid.vidWidth / 640.0f / Ovl_Scale();
    const float    left    = 8.0f * unit;
    const float    wide    = 96.0f * unit;
    const float    top     = 448.0f / 480.0f * 941.0f;
    const float    high    = 24.0f / 480.0f * 941.0f;
    const float    mouseX  = uid.mouseX / Ovl_Scale();
    const float    mouseY  = uid.mouseY / Ovl_Scale();
    const qboolean lit     = (qboolean)(mouseX >= left && mouseX < left + wide && mouseY >= top && mouseY < top + high);
    const int      seconds = Q_max(cls.realtime - clc.connectStartTime, 0) / 1000;
    const char    *address = NET_AdrToStringwPort(clc.serverAddress);
    const serverEntry_t *server = Servers_Find(address);
    const char    *name    = server && *server->name ? server->name : clc.servername;
    const float    room    = 660.0f;
    const vec4_t   button  = {0.16f, 0.16f, 0.16f, 0.95f};
    const float    place   = 0.5f - 0.5f * cos(Sys_Milliseconds() * 0.002f);

    UI_DrawMenuBackground();
    Ovl_Frame(OVL_ART "panel", middle - 360.0f, 340.0f, 720.0f, 230.0f, 18.0f, loadPanel);
    Ovl_Text("Conectando", middle, 384.0f, 22.0f, 0.5f, loadGold);
    Ovl_TextFit(name, middle - Q_min(Ovl_TextWidth(name, 30.0f), room) * 0.5f, 428.0f, 30.0f, room, loadWhite);
    if (strcmp(name, address)) {
        Ovl_Text(address, middle, 466.0f, 19.0f, 0.5f, loadGray);
    }
    Ovl_Box(middle - 300.0f, 504.0f, 600.0f, 5.0f, loadTrack);
    Ovl_Box(middle - 300.0f + 480.0f * place, 504.0f, 120.0f, 5.0f, loadGold);
    if (*clc.serverMessage) {
        Ovl_Text(clc.serverMessage, middle, 538.0f, 18.0f, 0.5f, loadCream);
    } else if (seconds >= 4) {
        Ovl_Text(va("El servidor no contesta todav\xED" "a (%i s)", seconds), middle, 538.0f, 18.0f, 0.5f, loadGray);
    }

    Ovl_Frame(OVL_ART "relleno", left, top, wide, high, 8.0f, lit ? loadGold : button);
    Ovl_Text("Cancelar", left + wide * 0.5f, top + high * 0.5f, 21.0f, 0.5f, lit ? loadBlack : loadWhite);
}

// The single player keeps its screens
static qboolean Loading_Modern(qboolean loading)
{
    return (qboolean)(UI_ModernMenu() && (!loading || atoi(Loading_ServerValue("g_gametype", "g_gametype")) >= 1));
}

qboolean UI_DrawLoading(qboolean loading)
{
    if (!Loading_Modern(loading)) {
        return qfalse;
    }

    re.Set2DWindow(0, 0, uid.vidWidth, uid.vidHeight, 0, uid.vidWidth, uid.vidHeight, 0, -1, 1);
    re.Scissor(0, 0, uid.vidWidth, uid.vidHeight);
    if (loading) {
        Loading_DrawMap();
    } else {
        Loading_DrawConnecting();
    }
    re.SetColor(NULL);

    // The automatic tests cannot ask for a picture while the map loads
    if (loading && developer->integer && Cvar_VariableIntegerValue("ovl_fotosCarga")) {
        static int lastShot = -1;
        const int  shot     = (int)(progress * Q_max(Cvar_VariableValue("ovl_fotosCarga"), 1.0f));

        if (shot != lastShot) {
            lastShot = shot;
            Cbuf_ExecuteText(EXEC_NOW, "screenshot\n");
        }
    }
    return qtrue;
}
