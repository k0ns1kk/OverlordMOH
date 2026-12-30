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
// Server browser.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_uimainmenu.h"
#include "cl_serverlist.h"
#include "cl_uiservers.h"

// cl_ui.cpp
void     UI_PopMenu(qboolean restore_cvars);
qboolean UI_ConsoleIsVisible(void);

#define SRV_X       44.0f
#define SRV_Y       36.0f
#define SRV_HEIGHT  869.0f
#define SRV_PAD     28.0f
#define SRV_LEFT    (SRV_X + SRV_PAD)
#define SRV_HEAD    222.0f // titles of the columns
#define SRV_ROWS_Y  248.0f
#define SRV_ROW     37.0f
#define SRV_VISIBLE 14
#define SRV_FOOT    790.0f

static const vec4_t srvWhite  = {0.96f, 0.95f, 0.91f, 1.0f};
static const vec4_t srvCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t srvGray   = {0.72f, 0.70f, 0.66f, 1.0f};
static const vec4_t srvDim    = {0.42f, 0.41f, 0.39f, 1.0f};
static const vec4_t srvGold   = {0.94f, 0.72f, 0.27f, 1.0f};
static const vec4_t srvBlack  = {0.05f, 0.04f, 0.03f, 1.0f};
static const vec4_t srvPanel  = {1.0f, 1.0f, 1.0f, 0.96f};
static const vec4_t srvButton = {0.16f, 0.16f, 0.16f, 1.0f};
static const vec4_t srvHover  = {0.29f, 0.27f, 0.24f, 1.0f};
static const vec4_t srvField  = {0.09f, 0.09f, 0.09f, 1.0f};
static const vec4_t srvLine   = {0.55f, 0.49f, 0.39f, 0.60f};
static const vec4_t srvGreen  = {0.45f, 0.80f, 0.36f, 1.0f};
static const vec4_t srvRed    = {0.90f, 0.40f, 0.32f, 1.0f};

enum {
    FIELD_SEARCH,
    FIELD_ADDRESS,
    FIELD_PASSWORD
};

enum {
    COLUMN_STAR,
    COLUMN_NAME,
    COLUMN_MAP,
    COLUMN_MODE,
    COLUMN_PLAYERS,
    COLUMN_PING,
    NUM_COLUMNS
};

typedef enum {
    SC_TAB,
    SC_BUTTON,
    SC_FILTER,
    SC_FIELD,
    SC_COLUMN,
    SC_ROW,
    SC_BAR
} serverControlType_t;

typedef enum {
    SA_SOURCE,
    SA_REFRESH,
    SA_CLOSE,
    SA_CONNECT,
    SA_ADD,
    SA_MODE,
    SA_EMPTY,
    SA_FULL,
    SA_FIELD,
    SA_SORT,
    SA_ROW,
    SA_BAR
} serverAction_t;

typedef struct {
    serverControlType_t type;
    serverAction_t      action;
    int                 value;
    UIRect2D            area;
} serverControl_t;

static serverControl_t controls[64];
static int             numControls;
static serverEntry_t  *rows[MAX_SERVER_ENTRIES];
static int             numRows;

static cvar_t *ui_serverSource;
static cvar_t *ui_serverSort; // number of the column, negative for the other way
static cvar_t *ui_serverMode;
static cvar_t *ui_serverHideEmpty;
static cvar_t *ui_serverHideFull;

static const char *const sourceNames[NUM_SOURCES] = {"Internet", "Favoritos", "Recientes", "Red local"};
static const char *const columnNames[NUM_COLUMNS] = {"", "Servidor", "Mapa", "Modo", "Jugadores", "Ping"};

static float Srv_Width(void)
{
    return Ovl_Width() - 2.0f * SRV_X;
}

static float Srv_Right(void)
{
    return SRV_X + Srv_Width() - SRV_PAD;
}

static float Srv_ColumnX(int column)
{
    const float right = Srv_Right() - 16.0f;

    switch (column) {
    case COLUMN_STAR:
        return SRV_LEFT;
    case COLUMN_NAME:
        return SRV_LEFT + 44.0f;
    case COLUMN_MAP:
        return right - 590.0f;
    case COLUMN_MODE:
        return right - 370.0f;
    case COLUMN_PLAYERS:
        return right - 185.0f;
    case COLUMN_PING:
        return right - 72.0f;
    default:
        return right;
    }
}

static serverSource_t Srv_Source(void)
{
    return (serverSource_t)Q_clamp_int(ui_serverSource->integer, 0, NUM_SOURCES - 1);
}

static const char *Srv_ModeName(const serverEntry_t *server)
{
    return server->gametype ? UI_ModeName(server->gametype) : server->mode;
}

CLASS_DECLARATION(UIWidget, UIServersPanel, NULL) {
    {&W_LeftMouseDown,    &UIServersPanel::Pressed },
    {&W_LeftMouseDragged, &UIServersPanel::Dragged },
    {&W_LeftMouseUp,      &UIServersPanel::Released},
    {NULL,                NULL                     }
};

UIServersPanel::UIServersPanel()
{
    setBackgroundColor(UClear, true);
    setBorderStyle(border_none);
    AllowActivate(true);
    m_held      = -1;
    m_focus     = FIELD_SEARCH;
    m_top       = 0;
    m_clickTime = 0;
    m_bar       = 0;
    Com_Memset(m_selected, 0, sizeof(m_selected));
    Com_Memset(m_notice, 0, sizeof(m_notice));
    Com_Memset(m_fields, 0, sizeof(m_fields));
}

void UIServersPanel::Opened(void)
{
    m_held      = -1;
    m_bar       = 0;
    m_notice[0] = 0;
    SetSource(Srv_Source());
}

void UIServersPanel::SetSource(int source)
{
    Cvar_Set("ui_serverSource", va("%i", source));
    m_top = 0;
    Servers_Refresh((serverSource_t)source);
}

static int Srv_Compare(const void *a, const void *b)
{
    const serverEntry_t *first  = *(const serverEntry_t *const *)a;
    const serverEntry_t *second = *(const serverEntry_t *const *)b;
    const int            column = abs(ui_serverSort->integer);
    int                  result = 0;

    // The ones that do not answer are always at the end
    if (first->answered != second->answered) {
        return second->answered - first->answered;
    }

    switch (column) {
    case COLUMN_NAME:
        result = Q_stricmp(first->name, second->name);
        break;
    case COLUMN_MAP:
        result = Q_stricmp(UI_MapName(first->map), UI_MapName(second->map));
        break;
    case COLUMN_MODE:
        result = Q_stricmp(Srv_ModeName(first), Srv_ModeName(second));
        break;
    case COLUMN_PLAYERS:
        result = second->players - first->players;
        break;
    case COLUMN_PING:
        result = first->ping - second->ping;
        break;
    }
    if (ui_serverSort->integer < 0) {
        result = -result;
    }
    if (!result) {
        result = first->ping - second->ping;
    }
    return result ? result : strcmp(first->address, second->address);
}

static int Srv_CompareRecent(const void *a, const void *b)
{
    return (*(const serverEntry_t *const *)a)->recent - (*(const serverEntry_t *const *)b)->recent;
}

void UIServersPanel::BuildList(void)
{
    const serverSource_t source = Srv_Source();
    const char          *search = m_fields[FIELD_SEARCH].text;

    numRows = 0;
    for (int i = 0; i < Servers_Count(); i++) {
        serverEntry_t *server = Servers_Get(i);

        if (!Servers_In(server, source) || server->otherVersion) {
            continue;
        }
        if (*search && !Q_stristr(server->name, search) && !Q_stristr(server->map, search)
            && !Q_stristr(UI_MapName(server->map), search) && !Q_stristr(server->address, search)) {
            continue;
        }
        // What is not known yet is not hidden
        if (server->answered
            && ((ui_serverMode->integer && server->gametype != ui_serverMode->integer)
                || (ui_serverHideEmpty->integer && !server->players)
                || (ui_serverHideFull->integer && server->players >= server->maxPlayers))) {
            continue;
        }
        rows[numRows++] = server;
    }

    if (source == SOURCE_RECENT && !ui_serverSort->integer) {
        qsort(rows, numRows, sizeof(rows[0]), Srv_CompareRecent);
    } else {
        qsort(rows, numRows, sizeof(rows[0]), Srv_Compare);
    }
    m_top = Q_clamp_int(m_top, 0, Q_max(numRows - SRV_VISIBLE, 0));
}

static void Srv_Add(serverControlType_t type, serverAction_t action, int value, float x, float y, float w, float h)
{
    if (numControls < (int)ARRAY_LEN(controls)) {
        serverControl_t *control = &controls[numControls++];

        control->type   = type;
        control->action = action;
        control->value  = value;
        control->area   = UIRect2D(x, y, w, h);
    }
}

void UIServersPanel::BuildControls(void)
{
    const float right = Srv_Right();
    int         i;

    BuildList();

    numControls = 0;
    for (i = 0; i < NUM_SOURCES; i++) {
        Srv_Add(SC_TAB, SA_SOURCE, i, SRV_LEFT + 138.0f * i, 104.0f, 132.0f, 42.0f);
    }
    Srv_Add(SC_BUTTON, SA_REFRESH, 0, right - 256.0f, 104.0f, 140.0f, 42.0f);
    Srv_Add(SC_BUTTON, SA_CLOSE, 0, right - 110.0f, 104.0f, 110.0f, 42.0f);

    Srv_Add(SC_FIELD, SA_FIELD, FIELD_SEARCH, SRV_LEFT, 156.0f, 300.0f, 42.0f);
    Srv_Add(SC_FILTER, SA_MODE, 0, SRV_LEFT + 308.0f, 156.0f, 236.0f, 42.0f);
    Srv_Add(SC_FILTER, SA_EMPTY, 0, SRV_LEFT + 552.0f, 156.0f, 160.0f, 42.0f);
    Srv_Add(SC_FILTER, SA_FULL, 0, SRV_LEFT + 720.0f, 156.0f, 160.0f, 42.0f);

    for (i = COLUMN_NAME; i < NUM_COLUMNS; i++) {
        Srv_Add(SC_COLUMN, SA_SORT, i, Srv_ColumnX(i), SRV_HEAD - 16.0f, Srv_ColumnX(i + 1) - Srv_ColumnX(i), 32.0f);
    }
    for (i = 0; i < SRV_VISIBLE && m_top + i < numRows; i++) {
        Srv_Add(SC_ROW, SA_ROW, m_top + i, SRV_LEFT, SRV_ROWS_Y + SRV_ROW * i, right - 16.0f - SRV_LEFT, SRV_ROW - 3.0f);
    }
    if (numRows > SRV_VISIBLE) {
        Srv_Add(SC_BAR, SA_BAR, 0, right - 14.0f, SRV_ROWS_Y, 16.0f, SRV_ROW * SRV_VISIBLE - 3.0f);
    }

    Srv_Add(SC_FIELD, SA_FIELD, FIELD_ADDRESS, SRV_LEFT, SRV_FOOT + 24.0f, 270.0f, 46.0f);
    Srv_Add(SC_BUTTON, SA_ADD, 0, SRV_LEFT + 278.0f, SRV_FOOT + 24.0f, 200.0f, 46.0f);
    Srv_Add(SC_FIELD, SA_FIELD, FIELD_PASSWORD, SRV_LEFT + 498.0f, SRV_FOOT + 24.0f, 200.0f, 46.0f);
    Srv_Add(SC_BUTTON, SA_CONNECT, 0, right - 230.0f, SRV_FOOT + 24.0f, 230.0f, 46.0f);
}

int UIServersPanel::ControlAt(float x, float y)
{
    const UIPoint2D pos(x / Ovl_Scale(), y / Ovl_Scale());

    BuildControls();
    for (int i = 0; i < numControls; i++) {
        if (controls[i].area.contains(pos)) {
            return i;
        }
    }
    return -1;
}

void UIServersPanel::Select(int row)
{
    if (numRows) {
        row = Q_clamp_int(row, 0, numRows - 1);
        Q_strncpyz(m_selected, rows[row]->address, sizeof(m_selected));
        // the address field is for other servers
        m_fields[FIELD_ADDRESS].text[0] = 0;
        m_top = Q_clamp_int(m_top, row - SRV_VISIBLE + 1, row);
    }
}

void UIServersPanel::ClickRow(int row, qboolean star)
{
    const int      now    = Sys_Milliseconds();
    serverEntry_t *server = rows[row];

    if (star) {
        Servers_SetFavorite(server, (qboolean)!server->favorite);
        return;
    }
    if (!strcmp(server->address, m_selected) && now - m_clickTime < 450) {
        Connect();
        return;
    }
    m_clickTime = now;
    Select(row);
}

void UIServersPanel::AddAddress(void)
{
    serverEntry_t *server = Servers_Add(m_fields[FIELD_ADDRESS].text);

    if (!server) {
        Q_strncpyz(m_notice, "Escribe una direcci\xF3n v\xE1lida, por ejemplo 192.0.2.1:12203", sizeof(m_notice));
        m_focus = FIELD_ADDRESS;
        return;
    }
    Servers_SetFavorite(server, qtrue);
    Q_strncpyz(m_selected, server->address, sizeof(m_selected));
    m_fields[FIELD_ADDRESS].text[0] = 0;
    Cvar_Set("ui_serverSource", va("%i", SOURCE_FAVORITES));
}

void UIServersPanel::Connect(void)
{
    serverEntry_t *server;

    if (*m_fields[FIELD_ADDRESS].text) {
        server = Servers_Add(m_fields[FIELD_ADDRESS].text);
        if (!server) {
            Q_strncpyz(m_notice, "Esa direcci\xF3n no es v\xE1lida", sizeof(m_notice));
            return;
        }
    } else {
        server = Servers_Find(m_selected);
        if (!server) {
            Q_strncpyz(m_notice, "Elige un servidor de la lista o escribe su direcci\xF3n", sizeof(m_notice));
            return;
        }
    }

    Servers_Stop();
    Servers_Played(server);
    Cvar_Set("password", m_fields[FIELD_PASSWORD].text);
    Cbuf_ExecuteText(EXEC_INSERT, va("connect %s\n", server->address));
}

void UIServersPanel::Activate(int index)
{
    const serverControl_t control = controls[index];

    m_notice[0] = 0;
    switch (control.action) {
    case SA_SOURCE:
        SetSource(control.value);
        break;
    case SA_REFRESH:
        Servers_Refresh(Srv_Source());
        break;
    case SA_CLOSE:
        UI_PopMenu(qfalse);
        break;
    case SA_CONNECT:
        Connect();
        break;
    case SA_ADD:
        AddAddress();
        break;
    case SA_MODE:
        Cvar_Set("ui_serverMode", va("%i", (ui_serverMode->integer + 1) % 5));
        break;
    case SA_EMPTY:
        Cvar_Set("ui_serverHideEmpty", ui_serverHideEmpty->integer ? "0" : "1");
        break;
    case SA_FULL:
        Cvar_Set("ui_serverHideFull", ui_serverHideFull->integer ? "0" : "1");
        break;
    case SA_SORT:
        Cvar_Set("ui_serverSort", va("%i", ui_serverSort->integer == control.value ? -control.value : control.value));
        break;
    default:
        break;
    }
}

void UIServersPanel::MoveBar(float y)
{
    const float height = SRV_ROW * SRV_VISIBLE - 3.0f;
    const float grip   = Q_max(height * SRV_VISIBLE / Q_max(numRows, 1), 36.0f);
    const float place  = (y / Ovl_Scale() - SRV_ROWS_Y - grip * 0.5f) / Q_max(height - grip, 1.0f);

    m_top = Q_clamp_int((int)(place * (numRows - SRV_VISIBLE) + 0.5f), 0, Q_max(numRows - SRV_VISIBLE, 0));
}

void UIServersPanel::Pressed(Event *ev)
{
    const float x = ev->GetFloat(1);
    const float y = ev->GetFloat(2);

    m_held = ControlAt(x, y);
    if (m_held < 0) {
        return;
    }

    // The list can change before the button is released, so the rows act at once
    if (controls[m_held].action == SA_ROW) {
        m_notice[0] = 0;
        ClickRow(controls[m_held].value, (qboolean)(x / Ovl_Scale() < Srv_ColumnX(COLUMN_NAME) - 4.0f));
        m_held = -1;
    } else if (controls[m_held].action == SA_FIELD) {
        m_focus = controls[m_held].value;
        m_held  = -1;
    } else if (controls[m_held].action == SA_BAR) {
        m_bar  = 1;
        m_held = -1;
        MoveBar(y);
    }
}

void UIServersPanel::Dragged(Event *ev)
{
    if (m_bar) {
        MoveBar(ev->GetFloat(2));
    }
}

void UIServersPanel::Released(Event *ev)
{
    serverAction_t action;
    int            value;
    int            under;

    m_bar = 0;
    if (m_held < 0) {
        return;
    }

    action = controls[m_held].action;
    value  = controls[m_held].value;
    m_held = -1;
    under  = ControlAt(ev->GetFloat(1), ev->GetFloat(2));
    if (under >= 0 && controls[under].action == action && controls[under].value == value) {
        Activate(under);
    }
}

qboolean UIServersPanel::KeyEvent(int key, unsigned int time)
{
    int row = -1;

    BuildList();
    for (int i = 0; i < numRows; i++) {
        if (!strcmp(rows[i]->address, m_selected)) {
            row = i;
        }
    }

    switch (key) {
    case K_ENTER:
    case K_KP_ENTER:
        Connect();
        return qtrue;
    case K_UPARROW:
        Select(row - 1);
        return qtrue;
    case K_DOWNARROW:
        Select(row + 1);
        return qtrue;
    case K_PGUP:
        Select(row - SRV_VISIBLE);
        return qtrue;
    case K_PGDN:
        Select(row + SRV_VISIBLE);
        return qtrue;
    case K_MWHEELUP:
        m_top -= 3;
        return qtrue;
    case K_MWHEELDOWN:
        m_top += 3;
        return qtrue;
    case K_TAB:
        m_focus = (m_focus + 1) % ARRAY_LEN(m_fields);
        return qtrue;
    }
    return qfalse;
}

void UIServersPanel::CharEvent(int ch)
{
    char *text   = m_fields[m_focus].text;
    int   length = strlen(text);

    m_notice[0] = 0;
    if (ch == 'h' - 'a' + 1) {
        if (length) {
            text[length - 1] = 0;
        }
    } else if (ch == 'v' - 'a' + 1) {
        char *pasted = Sys_GetClipboardData();

        if (pasted) {
            for (const char *in = pasted; *in && length < (int)sizeof(m_fields[0].text) - 1; in++) {
                if ((unsigned char)*in >= 32) {
                    text[length++] = *in;
                }
            }
            text[length] = 0;
            Z_Free(pasted);
        }
    } else if (ch >= 32 && ch < 256 && ch != 127 && length < (int)sizeof(m_fields[0].text) - 1) {
        text[length]     = ch;
        text[length + 1] = 0;
    }
    if (m_focus == FIELD_SEARCH) {
        m_top = 0;
    }
}

void UIServersPanel::DrawRow(int row, qboolean lit)
{
    const serverEntry_t *server = rows[row];
    const float          x      = SRV_LEFT;
    const float          y      = SRV_ROWS_Y + SRV_ROW * (row - m_top);
    const float          middle = y + (SRV_ROW - 3.0f) * 0.5f;
    const qboolean       chosen = (qboolean)!strcmp(server->address, m_selected);
    const float         *text   = server->answered ? srvWhite : srvDim;
    const vec4_t         stripe = {1.0f, 1.0f, 1.0f, row % 2 ? 0.05f : 0.02f};

    Ovl_Box(x, y, Srv_Right() - 16.0f - x, SRV_ROW - 3.0f, stripe);
    if (chosen || lit) {
        const vec4_t back = {0.94f, 0.72f, 0.27f, chosen ? 0.24f : 0.10f};

        Ovl_Box(x, y, Srv_Right() - 16.0f - x, SRV_ROW - 3.0f, back);
        if (chosen) {
            Ovl_Box(x, y, 4.0f, SRV_ROW - 3.0f, srvGold);
        }
    }
    Ovl_Pic(OVL_ART "estrella", x + 13.0f, middle - 10.0f, 20.0f, 20.0f, server->favorite ? srvGold : srvDim);
    Ovl_TextFit(
        *server->name ? server->name : server->address,
        Srv_ColumnX(COLUMN_NAME),
        middle,
        19.0f,
        Srv_ColumnX(COLUMN_MAP) - Srv_ColumnX(COLUMN_NAME) - 16.0f,
        text
    );

    if (!server->answered) {
        Ovl_Text(server->asked ? "Consultando..." : "No responde", Srv_ColumnX(COLUMN_MAP), middle, 18.0f, 0.0f, srvDim);
        return;
    }
    Ovl_TextFit(UI_MapName(server->map), Srv_ColumnX(COLUMN_MAP), middle, 18.0f, 206.0f, srvCream);
    Ovl_TextFit(Srv_ModeName(server), Srv_ColumnX(COLUMN_MODE), middle, 18.0f, 176.0f, srvCream);
    Ovl_Text(
        va("%i / %i", server->players, server->maxPlayers),
        Srv_ColumnX(COLUMN_PLAYERS),
        middle,
        18.0f,
        0.0f,
        !server->players                         ? srvGray
        : server->players >= server->maxPlayers ? srvRed
                                                 : srvWhite
    );
    Ovl_Text(
        va("%i", server->ping),
        Srv_ColumnX(COLUMN_PING),
        middle,
        18.0f,
        0.0f,
        server->ping < 80 ? srvGreen : server->ping < 160 ? srvGold : srvRed
    );
}

void UIServersPanel::DrawEmpty(void)
{
    const serverSource_t source = Srv_Source();
    const float          x      = Ovl_Width() * 0.5f;
    const char          *title;
    const char          *help = "";
    int                  known = 0;

    for (int i = 0; i < Servers_Count(); i++) {
        known += Servers_In(Servers_Get(i), source) && !Servers_Get(i)->otherVersion;
    }

    if (known) {
        title = "Ning\xFAn servidor cumple los filtros";
        help  = "Borra la b\xFAsqueda o quita alg\xFAn filtro.";
    } else if (Servers_Busy(source)) {
        title = "Buscando servidores...";
    } else if (source == SOURCE_INTERNET) {
        title = "La lista p\xFA" "blica no entreg\xF3 servidores";
        help  = "Prueba Actualizar en un rato, o entra con la direcci\xF3n del servidor.";
    } else if (source == SOURCE_FAVORITES) {
        title = "A\xFAn no tienes favoritos";
        help  = "Aprieta la estrella de un servidor o agrega su direcci\xF3n abajo.";
    } else if (source == SOURCE_RECENT) {
        title = "A\xFAn no has entrado a un servidor desde aqu\xED";
    } else {
        title = "No hay servidores en tu red";
    }
    Ovl_Text(title, x, 470.0f, 26.0f, 0.5f, srvCream, qtrue);
    Ovl_Text(help, x, 508.0f, 19.0f, 0.5f, srvGray);
}

static void Srv_DrawField(const serverControl_t *control, const char *text, qboolean focus, qboolean lit)
{
    static const char *const hints[] = {"Buscar nombre o mapa", "Direcci\xF3n, ip:puerto", "Clave"};
    const float              x       = control->area.pos.x;
    const float              middle  = control->area.pos.y + control->area.size.height * 0.5f;
    const float              room    = control->area.size.width - 32.0f;
    char                     shown[64];

    Ovl_Frame(
        OVL_ART "relleno", x, control->area.pos.y, control->area.size.width, control->area.size.height, 8.0f, lit ? srvButton : srvField
    );
    Ovl_Box(
        x + 8.0f,
        control->area.pos.y + control->area.size.height - 3.0f,
        control->area.size.width - 16.0f,
        2.0f,
        focus ? srvGold : srvLine
    );

    Q_strncpyz(shown, text, sizeof(shown));
    if (control->value == FIELD_PASSWORD) {
        Com_Memset(shown, '*', strlen(shown));
    }
    if (!*shown) {
        Ovl_Text(hints[control->value], x + 16.0f, middle, 18.0f, 0.0f, srvDim);
    } else {
        // the end is what is being written
        const char *from = shown;

        while (*from && Ovl_TextWidth(from, 19.0f) > room) {
            from++;
        }
        Ovl_Text(from, x + 16.0f, middle, 19.0f, 0.0f, srvWhite);
        if (focus && (cls.realtime / 400) & 1) {
            Ovl_Box(x + 18.0f + Ovl_TextWidth(from, 19.0f), middle - 11.0f, 2.0f, 22.0f, srvGold);
        }
        return;
    }
    if (focus && (cls.realtime / 400) & 1) {
        Ovl_Box(x + 12.0f, middle - 11.0f, 2.0f, 22.0f, srvGold);
    }
}

void UIServersPanel::Draw(void)
{
    const serverSource_t source  = Srv_Source();
    int                  players = 0;
    int                  servers = 0;
    int                  hover;

    // The keys are for this panel as soon as it is open
    if (!IsActive() && !UI_ConsoleIsVisible()) {
        uWinMan.ActivateControl(this);
    }

    Servers_Frame();
    hover = ControlAt(uid.mouseX, uid.mouseY);

    if (clc.state <= CA_PRIMED) {
        UI_DrawMenuBackground();
    }
    Ovl_Frame(OVL_ART "panel", SRV_X, SRV_Y, Srv_Width(), SRV_HEIGHT, 18.0f, srvPanel);
    Ovl_Text("Servidores", SRV_LEFT, 74.0f, 34.0f, 0.0f, srvCream, qtrue);

    for (int i = 0; i < numRows; i++) {
        if (rows[i]->answered) {
            servers++;
            players += rows[i]->players;
        }
    }
    Ovl_Text(
        va("%s%i %s, %i %s",
           Servers_Busy(source) ? "Buscando...  " : "",
           servers,
           servers == 1 ? "servidor" : "servidores",
           players,
           players == 1 ? "jugador" : "jugadores"),
        Srv_Right(),
        76.0f,
        19.0f,
        1.0f,
        srvGray
    );
    Ovl_Box(SRV_LEFT, SRV_HEAD + 19.0f, Srv_Right() - SRV_LEFT, 1.0f, srvLine);
    Ovl_Box(SRV_LEFT, SRV_FOOT, Srv_Right() - SRV_LEFT, 1.0f, srvLine);
    if (!numRows) {
        DrawEmpty();
    }

    for (int i = 0; i < numControls; i++) {
        const serverControl_t *control = &controls[i];
        const float            x       = control->area.pos.x;
        const float            y       = control->area.pos.y;
        const float            w       = control->area.size.width;
        const float            h       = control->area.size.height;
        const float            middle  = y + h * 0.5f;
        const qboolean         lit     = (qboolean)(hover == i);

        switch (control->type) {
        case SC_TAB:
            {
                const qboolean open = (qboolean)(control->value == source);

                Ovl_Frame(OVL_ART "relleno", x, y, w, h, 8.0f, open ? srvGold : lit ? srvHover : srvButton);
                Ovl_Text(sourceNames[control->value], x + w * 0.5f, middle, 19.0f, 0.5f, open ? srvBlack : srvWhite);
                break;
            }
        case SC_FILTER:
            {
                const qboolean on = (qboolean)((control->action == SA_MODE    ? ui_serverMode
                                                : control->action == SA_EMPTY ? ui_serverHideEmpty
                                                                              : ui_serverHideFull)
                                                   ->integer
                                               != 0);
                const char *label = control->action == SA_EMPTY ? "Ocultar vac\xEDos" : "Ocultar llenos";

                if (control->action == SA_MODE) {
                    label = va("Modo: %s", ui_serverMode->integer ? UI_ModeName(ui_serverMode->integer) : "todos");
                }
                Ovl_Frame(OVL_ART "relleno", x, y, w, h, 8.0f, on ? srvGold : lit ? srvHover : srvButton);
                Ovl_Text(label, x + w * 0.5f, middle, 18.0f, 0.5f, on ? srvBlack : srvWhite);
                break;
            }
        case SC_BUTTON:
            {
                const qboolean main  = (qboolean)(control->action == SA_CONNECT);
                const char    *label = control->action == SA_REFRESH ? "Actualizar"
                                     : control->action == SA_CLOSE   ? "Volver"
                                     : control->action == SA_ADD     ? "Agregar a favoritos"
                                                                     : "Entrar";

                Ovl_Frame(
                    OVL_ART "relleno", x, y, w, h, 8.0f, main ? (lit ? srvCream : srvGold) : lit ? srvHover : srvButton
                );
                Ovl_Text(label, x + w * 0.5f, middle, main ? 24.0f : 18.0f, 0.5f, main ? srvBlack : srvWhite, main);
                break;
            }
        case SC_FIELD:
            Srv_DrawField(control, m_fields[control->value].text, (qboolean)(m_focus == control->value), lit);
            break;
        case SC_COLUMN:
            {
                const qboolean sorted = (qboolean)(abs(ui_serverSort->integer) == control->value);

                Ovl_Text(columnNames[control->value], x, middle, 17.0f, 0.0f, sorted ? srvGold : lit ? srvWhite : srvGray);
                if (sorted) {
                    Ovl_Box(x, y + h + 1.0f, Ovl_TextWidth(columnNames[control->value], 17.0f), 3.0f, srvGold);
                }
                break;
            }
        case SC_ROW:
            DrawRow(control->value, lit);
            break;
        case SC_BAR:
            {
                const float grip = Q_max(h * SRV_VISIBLE / numRows, 36.0f);

                Ovl_Box(x + 4.0f, y, 7.0f, h, srvField);
                Ovl_Box(
                    x + 4.0f, y + (h - grip) * m_top / (numRows - SRV_VISIBLE), 7.0f, grip, lit || m_bar ? srvGold : srvLine
                );
                break;
            }
        }
    }

    if (*m_notice) {
        Ovl_Text(m_notice, SRV_LEFT, SRV_FOOT + 92.0f, 18.0f, 0.0f, srvGold);
    } else {
        Ovl_Text(
            "Doble clic para entrar. La clave solo hace falta si el servidor la pide.",
            SRV_LEFT,
            SRV_FOOT + 92.0f,
            17.0f,
            0.0f,
            srvGray
        );
    }
    re.SetColor(NULL);
}

static UIWidgetContainer *serversContainer;
static UIServersPanel    *serversPanel;

static void UI_Servers_f(void)
{
    Menu *current = menuManager.CurrentMenu();

    if (!serversContainer || (current && !str::cmp(current->m_name, SERVERS_MENU))) {
        return;
    }
    serversContainer->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    serversPanel->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    serversPanel->Opened();
    UI_PushMenu(SERVERS_MENU);
}

// Before uWinMan.CreateMenus, which makes a menu of each container
void UI_CreateServers(void)
{
    ui_serverSource    = Cvar_Get("ui_serverSource", "0", CVAR_ARCHIVE);
    ui_serverSort      = Cvar_Get("ui_serverSort", "4", CVAR_ARCHIVE);
    ui_serverMode      = Cvar_Get("ui_serverMode", "0", CVAR_ARCHIVE);
    ui_serverHideEmpty = Cvar_Get("ui_serverHideEmpty", "0", CVAR_ARCHIVE);
    ui_serverHideFull  = Cvar_Get("ui_serverHideFull", "0", CVAR_ARCHIVE);

    Servers_Init();

    serversContainer = new UIWidgetContainer;
    serversContainer->setName(SERVERS_MENU);
    serversContainer->setAlwaysOnBottom(true);
    serversContainer->InitFrame(NULL, 0, 0, uid.vidWidth, uid.vidHeight, 0);
    serversContainer->setBackgroundColor(UClear, true);
    serversContainer->setBorderStyle(border_none);

    serversPanel = new UIServersPanel;
    serversPanel->InitFrame(serversContainer, 0, 0, uid.vidWidth, uid.vidHeight, 0);

    Cmd_AddCommand("servidores", UI_Servers_f);
}

void UI_ShutdownServers(void)
{
    // the windows are deleted with the rest of the interface
    serversContainer = NULL;
    serversPanel     = NULL;
    Servers_Shutdown();
}
