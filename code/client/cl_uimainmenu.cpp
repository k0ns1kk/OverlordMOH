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
// Main menu: play against bots, servers, settings and quit.
// It lies over the menu of the game, which can still be opened for the campaign.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_uimainmenu.h"
#include "cl_uiaccount.h"
#include "cl_account.h"

#define MENU_X      92.0f
#define MENU_Y      350.0f // middle of the first option
#define MENU_PITCH  68.0f
#define GAME_MENU_Y 318.0f // a match has more options
#define GAME_PITCH  54.0f
#define PAGE_Y      190.0f
#define PAGE_WIDTH  680.0f
#define PAGE_PAD    30.0f

static const vec4_t menuWhite  = {0.96f, 0.95f, 0.91f, 1.0f};
static const vec4_t menuCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t menuGray   = {0.72f, 0.70f, 0.66f, 1.0f};
static const vec4_t menuGold   = {0.94f, 0.72f, 0.27f, 1.0f};
static const vec4_t menuBlack  = {0.05f, 0.04f, 0.03f, 1.0f};
static const vec4_t menuPanel  = {1.0f, 1.0f, 1.0f, 0.94f};
static const vec4_t menuButton = {0.16f, 0.16f, 0.16f, 1.0f};
static const vec4_t menuHover  = {0.29f, 0.27f, 0.24f, 1.0f};
static const vec4_t menuLine   = {0.55f, 0.49f, 0.39f, 0.60f};

enum {
    PAGE_NONE,
    PAGE_PLAY,
    PAGE_SETTINGS
};

typedef enum {
    MC_OPTION, // of the list at the left
    MC_LINK,   // small one at the bottom
    MC_ACCOUNT,
    MC_CHOICE, // one of several, value is its number
    MC_BUTTON
} menuControlType_t;

typedef enum {
    MA_PAGE_PLAY,
    MA_PAGE_SETTINGS,
    MA_SERVERS,
    MA_BACK,
    MA_TEAM,
    MA_WEAPON,
    MA_SPECTATE,
    MA_NOTICES,
    MA_DISCONNECT,
    MA_QUIT,
    MA_ACCOUNT,
    MA_ORIGINAL,
    MA_MODERN,
    MA_MODE,
    MA_MAP,
    MA_BOTS,
    MA_START,
    MA_COMMAND
} menuAction_t;

typedef struct {
    menuControlType_t type;
    menuAction_t      action;
    int               value;
    const char       *label;
    UIRect2D          area;
} menuControl_t;

static menuControl_t menuControls[48];
static int           numMenuControls;

#define IN_LOBBY 1
#define IN_GAME  2

static const struct {
    const char  *name;
    menuAction_t action;
    int          page;
    int          where;
} menuOptions[] = {
    {"Volver a la partida", MA_BACK,          0,             IN_GAME           },
    {"Cambiar de equipo",   MA_TEAM,          0,             IN_GAME           },
    {"Cambiar de arma",     MA_WEAPON,        0,             IN_GAME           },
    {"Pasar a espectador",  MA_SPECTATE,      0,             IN_GAME           },
    {"Jugar",               MA_PAGE_PLAY,     PAGE_PLAY,     IN_LOBBY          },
    {"Notificaciones",      MA_NOTICES,       0,             IN_GAME           },
    {"Servidores",          MA_SERVERS,       0,             IN_LOBBY | IN_GAME},
    {"Ajustes",             MA_PAGE_SETTINGS, PAGE_SETTINGS, IN_LOBBY | IN_GAME},
    {"Desconectar",         MA_DISCONNECT,    0,             IN_GAME           },
    {"Salir",               MA_QUIT,          0,             IN_LOBBY | IN_GAME},
};

static const struct {
    const char *name;
    int         gametype;
} menuModes[] = {
    {"Todos contra todos", 1},
    {"Por equipos",        2},
    {"Por rondas",         3},
    {"Objetivo",           4},
};

static const struct {
    const char *name;
    const char *file;
} menuMaps[2][8] = {
    {
        {"Southern France",   "dm/mohdm1"},
        {"Destroyed Village", "dm/mohdm2"},
        {"Remagen",           "dm/mohdm3"},
        {"The Crossroads",    "dm/mohdm4"},
        {"Snowy Park",        "dm/mohdm5"},
        {"Stalingrad",        "dm/mohdm6"},
        {"Algiers",           "dm/mohdm7"},
        {NULL,                NULL       },
    },
    {
        {"The Hunt",          "obj/obj_team1"},
        {"V2 Rocket Facility", "obj/obj_team2"},
        {"Omaha Beach",       "obj/obj_team3"},
        {"The Bridge",        "obj/obj_team4"},
        {NULL,                NULL           },
    }
};

static const struct {
    const char *name;
    int         count;
} menuBots[] = {
    {"4",  4 },
    {"8",  8 },
    {"14", 14},
    {"20", 20},
    {"28", 28},
};

static const struct {
    const char *name;
    const char *about;
    const char *command;
} menuSettings[] = {
    {"Mira, vista y texturas", "Mira propia, campo de visi\xF3n y texturas HD o 4K", "ajustes\n"                                },
    {"Ajustar el HUD",         "Lugar, tama\xF1o y opacidad de cada parte",           "ajustar_hud\n"                            },
    {"Perfiles visuales",      "Guarda y recupera interfaz, mira y gr\xE1" "ficos",    "perfiles\n"                               },
    {"Controles",              "Teclas y mouse",                                      "pushmenu controls\n"                      },
    {"Video",                  "Resoluci\xF3n, brillo y calidad",                    "pushmenu video_options\n"                 },
    {"Sonido",                 "Vol\xFAmenes y calidad",                             "pushmenu audio_options\n"                 },
    {"Nombre y personaje",     "C\xF3mo te ven los dem\xE1s",                       "ui_getplayermodel\npushmenu mpoptions\n" },
    {"Opciones avanzadas",     "Detalles del juego original",                         "pushmenu advancedoptions\n"               },
};

const char *UI_MapName(const char *file)
{
    const char *slash = strrchr(file, '/');

    for (size_t i = 0; i < ARRAY_LEN(menuMaps); i++) {
        for (size_t j = 0; j < ARRAY_LEN(menuMaps[i]) && menuMaps[i][j].name; j++) {
            if (!Q_stricmp(menuMaps[i][j].file, file)) {
                return menuMaps[i][j].name;
            }
        }
    }
    return slash ? slash + 1 : file;
}

const char *UI_ModeName(int gametype)
{
    for (size_t i = 0; i < ARRAY_LEN(menuModes); i++) {
        if (menuModes[i].gametype == gametype) {
            return menuModes[i].name;
        }
    }
    return "";
}

static qboolean Menu_InGame(void)
{
    return (qboolean)(clc.state > CA_PRIMED);
}

// Narrow screens have less room beside the options
static float Menu_PageX(void)
{
    return Q_min(560.0f, Ovl_Width() - PAGE_WIDTH - 14.0f);
}

// Before whatever waits in the buffer, such as the rest of a script
static void Menu_Run(const char *commands)
{
    Cbuf_ExecuteText(EXEC_INSERT, commands);
}

CLASS_DECLARATION(UIWidget, UIMainPanel, NULL) {
    {&W_LeftMouseDown, &UIMainPanel::Pressed },
    {&W_LeftMouseUp,   &UIMainPanel::Released},
    {NULL,             NULL                  }
};

UIMainPanel::UIMainPanel()
{
    setBackgroundColor(UClear, true);
    setBorderStyle(border_none);
    AllowActivate(true);
    m_mode     = 0;
    m_map      = 0;
    m_bots     = 2;
    m_original = 0;
    m_page     = PAGE_NONE;
    m_held     = -1;
}

void UIMainPanel::Opened(qboolean reset)
{
    m_held = -1;
    if (reset) {
        m_original = 0;
        m_page     = PAGE_NONE;
    }
    Resize();
}

// The controls of the game would show around the new ones and take the mouse.
// The game shows them again by itself, so this is done on each frame.
void UIMainPanel::ShowOriginal(void)
{
    const qboolean covered = (qboolean)(m_original || !Menu_InGame());
    Menu          *menu    = menuManager.FindMenu("main");

    for (UIWidget *widget = m_parent->getFirstChild(); widget; widget = m_parent->getNextChild(widget)) {
        if (widget != this) {
            widget->setShow(m_original && widget->isEnabled());
        }
    }

    // A match stays in view behind the new menu
    if (menu && menu->isFullscreen() != covered) {
        Event fill(EV_Layout_BGFill);

        menu->setFullscreen(covered);
        fill.AddFloat(0.0f);
        fill.AddFloat(0.0f);
        fill.AddFloat(0.0f);
        fill.AddFloat(covered ? 1.0f : 0.0f);
        m_parent->ProcessEvent(fill);
        m_parent->setBackgroundColor(covered ? UWhite : UClear, true);
    }
}

// While the menu of the game is shown, only the button to come back stays
void UIMainPanel::Resize(void)
{
    ShowOriginal();
    BringToFront();

    if (m_original) {
        const float scale = Ovl_Scale();

        setFrame(UIRect2D(uid.vidWidth - 236.0f * scale, 14.0f * scale, 222.0f * scale, 40.0f * scale));
    } else {
        // The menu of the game leaves a line at the edges
        setFrame(UIRect2D(-2, -2, uid.vidWidth + 4, uid.vidHeight + 4));
    }
}

static void
Menu_Add(menuControlType_t type, menuAction_t action, int value, const char *label, float x, float y, float w, float h)
{
    menuControl_t *control;

    if (numMenuControls == ARRAY_LEN(menuControls)) {
        return;
    }

    control         = &menuControls[numMenuControls++];
    control->type   = type;
    control->action = action;
    control->value  = value;
    control->label  = label;
    control->area   = UIRect2D(x, y, w, h);
}

int UIMainPanel::BuildControls(void)
{
    const float left   = Menu_PageX() + PAGE_PAD;
    const float inside = PAGE_WIDTH - 2.0f * PAGE_PAD;
    float       y      = MENU_Y - MENU_PITCH * 0.5f;
    float       pitch  = MENU_PITCH;
    size_t      i;

    numMenuControls = 0;

    if (m_original) {
        Menu_Add(MC_BUTTON, MA_MODERN, 0, "Volver al men\xFA nuevo", 0.0f, 0.0f, 222.0f, 40.0f);
        return numMenuControls;
    }

    if (Menu_InGame()) {
        y     = GAME_MENU_Y - GAME_PITCH * 0.5f;
        pitch = GAME_PITCH;
    }
    for (i = 0; i < ARRAY_LEN(menuOptions); i++) {
        if (menuOptions[i].where & (Menu_InGame() ? IN_GAME : IN_LOBBY)) {
            Menu_Add(MC_OPTION, menuOptions[i].action, menuOptions[i].page, menuOptions[i].name, MENU_X, y, 420.0f, pitch);
            y += pitch;
        }
    }
    Menu_Add(MC_ACCOUNT, MA_ACCOUNT, 0, "", MENU_X - 6.0f, 800.0f, 380.0f, 64.0f);
    Menu_Add(MC_LINK, MA_ORIGINAL, 0, "Campa\xF1" "a y men\xFA original", MENU_X, 876.0f, 260.0f, 30.0f);

    if (m_page == PAGE_PLAY) {
        const int   objective = menuModes[m_mode].gametype == 4;
        const float mapWidth  = (inside - 6.0f) * 0.5f;

        y = PAGE_Y + 118.0f;

        for (i = 0; i < ARRAY_LEN(menuModes); i++) {
            // The first name is the longest one
            const float w = i ? 144.0f : 170.0f;

            Menu_Add(MC_CHOICE, MA_MODE, i, menuModes[i].name, left + (i ? 176.0f + 150.0f * (i - 1) : 0.0f), y, w, 42.0f);
        }
        for (i = 0; menuMaps[objective][i].name; i++) {
            Menu_Add(
                MC_CHOICE,
                MA_MAP,
                i,
                menuMaps[objective][i].name,
                left + (i % 2) * (mapWidth + 6.0f),
                PAGE_Y + 212.0f + (i / 2) * 48.0f,
                mapWidth,
                42.0f
            );
        }
        for (i = 0; i < ARRAY_LEN(menuBots); i++) {
            Menu_Add(MC_CHOICE, MA_BOTS, i, menuBots[i].name, left + 78.0f * i, PAGE_Y + 456.0f, 72.0f, 42.0f);
        }
        // The space of the longest list is kept, so nothing moves with the mode
        Menu_Add(MC_BUTTON, MA_START, 0, "Empezar partida", left, PAGE_Y + 528.0f, inside, 52.0f);
    } else if (m_page == PAGE_SETTINGS) {
        for (i = 0; i < ARRAY_LEN(menuSettings); i++) {
            Menu_Add(MC_BUTTON, MA_COMMAND, i, menuSettings[i].name, left, PAGE_Y + 84.0f + 70.0f * i, inside, 63.0f);
        }
    }

    return numMenuControls;
}

int UIMainPanel::ControlAt(float x, float y)
{
    const UIPoint2D pos((x - m_screenframe.pos.x) / Ovl_Scale(), (y - m_screenframe.pos.y) / Ovl_Scale());
    const int       count = BuildControls();

    for (int i = 0; i < count; i++) {
        if (menuControls[i].area.contains(pos)) {
            return i;
        }
    }

    return -1;
}

void UIMainPanel::StartMatch(void)
{
    const int gametype = menuModes[m_mode].gametype;
    const int bots     = menuBots[m_bots].count;

    // Not announced anywhere
    Menu_Run(va(
        "set g_gametype %i\nset sv_maxclients 2\nset sv_maxbots %i\nset sv_numbots %i\nset g_doWarmup 0\n"
        "set sv_gamespy 0\nset timelimit %i\nset sv_hostname \"Partida local con bots\"\nmap %s\n",
        gametype,
        bots,
        bots,
        gametype <= 2 ? 10 : 0,
        menuMaps[gametype == 4][m_map].file
    ));
}

void UIMainPanel::Activate(int index)
{
    const menuControl_t control = menuControls[index];

    uii.Snd_PlaySound("sound/menu/apply.wav");

    switch (control.action) {
    case MA_PAGE_PLAY:
    case MA_PAGE_SETTINGS:
        m_page = m_page == control.value ? PAGE_NONE : control.value;
        break;
    case MA_NOTICES:
        Menu_Run("notificaciones\n");
        break;
    case MA_SERVERS:
        Menu_Run("servidores\n");
        break;
    case MA_TEAM:
        UI_ForceMenuOff(true);
        Menu_Run("pushmenu_teamselect\n");
        break;
    case MA_WEAPON:
        UI_ForceMenuOff(true);
        Menu_Run("pushmenu_weaponselect\n");
        break;
    case MA_SPECTATE:
        UI_ForceMenuOff(true);
        Menu_Run("spectator\n");
        break;
    case MA_BACK:
        UI_ForceMenuOff(true);
        break;
    case MA_ACCOUNT:
        Menu_Run("cuenta\n");
        break;
    case MA_DISCONNECT:
        Menu_Run("disconnect\n");
        break;
    case MA_QUIT:
        Menu_Run("quit\n");
        break;
    case MA_ORIGINAL:
    case MA_MODERN:
        m_original = control.action == MA_ORIGINAL;
        m_page     = PAGE_NONE;
        Resize();
        break;
    case MA_MODE:
        // The maps of the objective mode are others
        if ((menuModes[m_mode].gametype == 4) != (menuModes[control.value].gametype == 4)) {
            m_map = 0;
        }
        m_mode = control.value;
        break;
    case MA_MAP:
        m_map = control.value;
        break;
    case MA_BOTS:
        m_bots = control.value;
        break;
    case MA_START:
        StartMatch();
        break;
    case MA_COMMAND:
        Menu_Run(menuSettings[control.value].command);
        break;
    }
}

void UIMainPanel::Pressed(Event *ev)
{
    m_held = ControlAt(ev->GetFloat(1), ev->GetFloat(2));
}

// The controls act when the mouse is released over them
void UIMainPanel::Released(Event *ev)
{
    const int held = m_held;

    m_held = -1;
    if (held >= 0 && ControlAt(ev->GetFloat(1), ev->GetFloat(2)) == held) {
        Activate(held);
    }
}

// Layers that move apart with the mouse
void UI_DrawMenuBackground(void)
{
    static const vec4_t sky    = {1.0f, 1.0f, 1.0f, 1.0f};
    static const vec4_t smoke  = {0.14f, 0.12f, 0.13f, 0.75f};
    static const vec4_t distant = {0.29f, 0.225f, 0.20f, 1.0f};
    static const vec4_t near_  = {0.045f, 0.05f, 0.057f, 1.0f};
    static const vec4_t haze   = {0.90f, 0.62f, 0.35f, 0.42f};
    static const vec4_t shade  = {0.0f, 0.0f, 0.0f, 0.80f};
    static float        shift;
    const float         width  = Ovl_Width();
    // Whatever the shape of the screen is, the drawing covers it and its right side stays in view
    const float         scale  = Q_max(941.0f / 1152.0f, width / 2048.0f) * 1.03f;
    const float         left   = width - 2048.0f * scale;
    const float         top    = 941.0f - 1152.0f * scale;
    const float         time   = cls.realtime * 0.001f;
    const float         mouse  = uid.vidWidth ? (float)uid.mouseX / uid.vidWidth - 0.5f : 0.0f;

    shift += (mouse - shift) * Q_min(cls.frametime * 0.004f, 1.0f);
    if (Menu_InGame()) {
        static const vec4_t dim = {0.0f, 0.0f, 0.0f, 0.45f};

        Ovl_Box(0.0f, 0.0f, width + 4.0f, 945.0f, dim);
        Ovl_Pic(OVL_ART "sombra", 0.0f, 0.0f, Q_min(width, 1000.0f), 945.0f, shade);
        return;
    }

#define LAYER_X(amount) (left + (0.5f - shift) * (amount))

    Ovl_Pic(OVL_ART "menu-cielo", LAYER_X(0.0f), top, 2048.0f * scale, 1152.0f * scale, sky);
    for (int i = 0; i < 2; i++) {
        const float sway = sin(time * 0.17f + i * 2.0f) * 14.0f;

        Ovl_Pic(
            OVL_ART "menu-humo",
            LAYER_X(8.0f) + (i ? 1540.0f : 860.0f) * scale + sway,
            top + (i ? 250.0f : 120.0f) * scale + sin(time * 0.11f + i) * 8.0f,
            (i ? 430.0f : 540.0f) * scale,
            (i ? 650.0f : 770.0f) * scale,
            smoke
        );
    }
    Ovl_Pic(OVL_ART "menu-lejos", LAYER_X(14.0f), top + 500.0f * scale, 2048.0f * scale, 512.0f * scale, distant);
    Ovl_Pic(OVL_ART "bruma", 0.0f, top + 820.0f * scale, width, 332.0f * scale, haze);
    Ovl_Pic(OVL_ART "menu-cerca", LAYER_X(38.0f), top + 640.0f * scale, 2048.0f * scale, 512.0f * scale, near_);
    Ovl_Pic(OVL_ART "sombra", 0.0f, 0.0f, Q_min(width, 1000.0f), 941.0f, shade);
#undef LAYER_X
}

void UIMainPanel::Draw(void)
{
    const int       hover = m_held >= 0 ? m_held : ControlAt(uid.mouseX, uid.mouseY);
    const int       count = numMenuControls;

    if (!m_original) {
        UI_DrawMenuBackground();

        Ovl_Text("Cliente de la", MENU_X, 150.0f, 34.0f, 0.0f, menuCream);
        Ovl_Text("COMUNIDAD", MENU_X - 3.0f, 200.0f, 66.0f, 0.0f, menuWhite, qtrue);
        Ovl_Box(MENU_X, 252.0f, 74.0f, 4.0f, menuGold);
    }

    if (!m_original && m_page != PAGE_NONE) {
        const float left   = Menu_PageX() + PAGE_PAD;
        const float height = m_page == PAGE_PLAY ? 610.0f : 84.0f + 70.0f * ARRAY_LEN(menuSettings) + 14.0f;

        Ovl_Frame(OVL_ART "panel", Menu_PageX(), PAGE_Y, PAGE_WIDTH, height, 18.0f, menuPanel);
        Ovl_Text(m_page == PAGE_PLAY ? "Partida con bots" : "Ajustes", left, PAGE_Y + 40.0f, 32.0f, 0.0f, menuCream, qtrue);
        Ovl_Box(left, PAGE_Y + 70.0f, PAGE_WIDTH - 2.0f * PAGE_PAD, 1.0f, menuLine);
        if (m_page == PAGE_PLAY) {
            Ovl_Text("Modo", left, PAGE_Y + 97.0f, 20.0f, 0.0f, menuGray);
            Ovl_Text("Mapa", left, PAGE_Y + 190.0f, 20.0f, 0.0f, menuGray);
            Ovl_Text("Bots", left, PAGE_Y + 434.0f, 20.0f, 0.0f, menuGray);
        }
    }

    for (int i = 0; i < count; i++) {
        const menuControl_t *control = &menuControls[i];
        const float          x       = control->area.pos.x;
        const float          y       = control->area.pos.y;
        const float          w       = control->area.size.width;
        const float          h       = control->area.size.height;
        const float          middle  = y + h * 0.5f;
        const qboolean       lit     = (qboolean)(hover == i);

        if (control->type == MC_OPTION) {
            const qboolean open = (qboolean)(control->value != PAGE_NONE && control->value == m_page);

            if (lit || open) {
                const vec4_t glow = {0.94f, 0.72f, 0.27f, lit ? 0.26f : 0.16f};

                Ovl_Pic(OVL_ART "sombra", x - 24.0f, y + 5.0f, w, h - 10.0f, glow);
                Ovl_Box(x - 24.0f, y + 5.0f, 5.0f, h - 10.0f, menuGold);
            }
            Ovl_Text(control->label, x, middle, Menu_InGame() ? 34.0f : 40.0f, 0.0f, lit || open ? menuGold : menuWhite, qtrue);
        } else if (control->type == MC_ACCOUNT) {
            const accountInfo_t info   = Account_Info();
            const qboolean      signed_ = (qboolean)(info.state == ACCOUNT_SIGNED);

            UI_DrawOwnPicture(x + 32.0f, middle, 64.0f);
            Ovl_TextFit(
                signed_ ? info.name : "Conectar con Overlord", x + 78.0f, middle - 12.0f, 23.0f, w - 80.0f, lit ? menuGold : menuWhite
            );
            Ovl_TextFit(
                va("Jugando como %s", Cvar_VariableString("name")), x + 78.0f, middle + 15.0f, 17.0f, w - 80.0f, menuGray
            );
        } else if (control->type == MC_LINK) {
            Ovl_Text(control->label, x, middle, 19.0f, 0.0f, lit ? menuGold : menuGray);
        } else if (control->type == MC_CHOICE) {
            const qboolean chosen = (qboolean)(
                control->value == (control->action == MA_MODE ? m_mode : control->action == MA_MAP ? m_map : m_bots)
            );

            Ovl_Frame(OVL_ART "relleno", x, y, w, h, 8.0f, chosen ? menuGold : lit ? menuHover : menuButton);
            Ovl_Text(control->label, x + w * 0.5f, middle, 18.0f, 0.5f, chosen ? menuBlack : menuWhite);
        } else if (control->action == MA_COMMAND) {
            Ovl_Frame(OVL_ART "relleno", x, y, w, h, 9.0f, lit ? menuHover : menuButton);
            Ovl_Text(control->label, x + 20.0f, middle - 13.0f, 23.0f, 0.0f, lit ? menuGold : menuWhite, qtrue);
            Ovl_Text(menuSettings[control->value].about, x + 20.0f, middle + 15.0f, 17.0f, 0.0f, menuGray);
        } else {
            const qboolean start = (qboolean)(control->action == MA_START);

            Ovl_Frame(OVL_ART "relleno", x, y, w, h, 9.0f, start ? (lit ? menuCream : menuGold) : lit ? menuHover : menuButton);
            Ovl_Text(control->label, x + w * 0.5f, middle, start ? 25.0f : 19.0f, 0.5f, start ? menuBlack : menuWhite, start);
        }
    }

    re.SetColor(NULL);
}

static UIMainPanel *mainPanel;

void UI_MainMenuOpened(qboolean reset)
{
    if (mainPanel) {
        mainPanel->Opened(reset);
    }
}

void UI_MainMenuResized(void)
{
    if (mainPanel) {
        mainPanel->Resize();
    }
}

void UI_MainMenuRefresh(void)
{
    if (mainPanel) {
        mainPanel->ShowOriginal();
    }
}

qboolean UI_ModernMenu(void)
{
    return (qboolean)(mainPanel != NULL);
}

// Before uWinMan.CreateMenus, which makes a menu of each container
void UI_CreateMainMenu(void)
{
    if (!Cvar_Get("ui_modernMenu", "1", CVAR_ARCHIVE)->integer) {
        return;
    }

    for (UIWidget *widget = uWinMan.getFirstChild(); widget; widget = uWinMan.getNextChild(widget)) {
        if (!str::cmp(widget->getName(), "main")) {
            mainPanel = new UIMainPanel;
            mainPanel->InitFrame(widget, 0, 0, uid.vidWidth, uid.vidHeight, 0);
            break;
        }
    }
}

void UI_ShutdownMainMenu(void)
{
    // deleted with the rest of the interface
    mainPanel = NULL;
}
