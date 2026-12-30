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
// History of the notices and of the chat, for what was missed while playing.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_uimainmenu.h"
#include "cl_notices.h"
#include "cl_uinotices.h"

#define NOTICES_MENU "ovl_avisos"
#define PAST_WIDTH   900.0f
#define PAST_HEIGHT  680.0f
#define PAST_Y       130.0f
#define PAST_ROWS    16
#define PAST_PITCH   32.0f

static const vec4_t pastWhite  = {0.94f, 0.94f, 0.91f, 1.0f};
static const vec4_t pastCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t pastGray   = {0.62f, 0.61f, 0.58f, 1.0f};
static const vec4_t pastPanel  = {1.0f, 1.0f, 1.0f, 0.95f};
static const vec4_t pastLine   = {0.50f, 0.45f, 0.36f, 0.55f};
static const vec4_t pastGold   = {0.94f, 0.72f, 0.27f, 1.0f};
static const vec4_t pastButton = {0.17f, 0.17f, 0.17f, 1.0f};
static const vec4_t pastHover  = {0.27f, 0.26f, 0.24f, 1.0f};
static const vec4_t pastBlack  = {0.05f, 0.04f, 0.03f, 1.0f};

static const char *const pastButtons[] = {"Todo", "Avisos", "Chat", "Cerrar"};
#define PAST_CLOSE 3

static UIRect2D Past_Area(int button)
{
    const float right = (Ovl_Width() + PAST_WIDTH) * 0.5f - 26.0f;

    return UIRect2D(right - 112.0f * (ARRAY_LEN(pastButtons) - button) + 6.0f, PAST_Y + 20.0f, 106.0f, 36.0f);
}

static int Past_ButtonAt(float x, float y)
{
    const UIPoint2D pos(x / Ovl_Scale(), y / Ovl_Scale());

    for (size_t i = 0; i < ARRAY_LEN(pastButtons); i++) {
        if (Past_Area(i).contains(pos)) {
            return i;
        }
    }
    return -1;
}

static qboolean Past_InTab(const noticePast_t *entry, int tab)
{
    return (qboolean)(!tab || (entry->kind == NOTICE_CHAT) == (tab == 2));
}

CLASS_DECLARATION(UIWidget, UINoticesPanel, NULL) {
    {&W_LeftMouseDown, &UINoticesPanel::Pressed},
    {NULL,             NULL                    }
};

UINoticesPanel::UINoticesPanel()
{
    setBackgroundColor(UClear, true);
    setBorderStyle(border_none);
    AllowActivate(true);
    m_tab = m_top = 0;
}

void UINoticesPanel::Opened(void)
{
    m_top = 0;
}

void UINoticesPanel::Pressed(Event *ev)
{
    const int button = Past_ButtonAt(ev->GetFloat(1), ev->GetFloat(2));

    if (button == PAST_CLOSE) {
        Cbuf_AddText("popmenu 0\n");
    } else if (button >= 0) {
        m_tab = button;
        m_top = 0;
    }
}

qboolean UINoticesPanel::KeyEvent(int key, unsigned int time)
{
    switch (key) {
    case K_MWHEELUP:
    case K_UPARROW:
        m_top -= 3;
        return qtrue;
    case K_MWHEELDOWN:
    case K_DOWNARROW:
        m_top += 3;
        return qtrue;
    default:
        return qfalse;
    }
}

void UINoticesPanel::Draw(void)
{
    const float x     = (Ovl_Width() - PAST_WIDTH) * 0.5f;
    const int   hover = Past_ButtonAt(uid.mouseX, uid.mouseY);
    int         count = 0;
    int         row   = 0;

    if (!IsActive() && !UI_ConsoleIsVisible()) {
        uWinMan.ActivateControl(this);
    }
    if (clc.state != CA_ACTIVE) {
        UI_DrawMenuBackground();
    }

    Ovl_Frame(OVL_ART "panel", x, PAST_Y, PAST_WIDTH, PAST_HEIGHT, 18.0f, pastPanel);
    Ovl_Text("Notificaciones", x + 26.0f, PAST_Y + 38.0f, 32.0f, 0.0f, pastCream, qtrue);
    Ovl_Box(x + 26.0f, PAST_Y + 74.0f, PAST_WIDTH - 52.0f, 1.0f, pastLine);

    for (size_t i = 0; i < ARRAY_LEN(pastButtons); i++) {
        const UIRect2D area   = Past_Area(i);
        const qboolean chosen = (qboolean)(m_tab == (int)i);

        Ovl_Frame(
            OVL_ART "relleno",
            area.pos.x,
            area.pos.y,
            area.size.width,
            area.size.height,
            8.0f,
            chosen ? pastGold : hover == (int)i ? pastHover : pastButton
        );
        Ovl_Text(
            pastButtons[i],
            area.pos.x + area.size.width * 0.5f,
            area.pos.y + area.size.height * 0.5f,
            19.0f,
            0.5f,
            chosen ? pastBlack : pastWhite
        );
    }

    for (int i = 0; i < Notices_NumPast(); i++) {
        count += Past_InTab(Notices_Past(i), m_tab);
    }
    m_top = Q_clamp_int(m_top, 0, Q_max(0, count - PAST_ROWS));

    for (int i = 0, seen = 0; i < Notices_NumPast() && row < PAST_ROWS; i++) {
        const noticePast_t *entry = Notices_Past(i);
        const float         y     = PAST_Y + 106.0f + PAST_PITCH * row;

        if (!Past_InTab(entry, m_tab) || seen++ < m_top) {
            continue;
        }
        Ovl_Text(va("%02i:%02i", entry->hour, entry->minute), x + 28.0f, y, 17.0f, 0.0f, pastGray);
        Notices_DrawIcon(entry->kind, x + 104.0f, y, 20.0f);
        Ovl_TextFit(entry->text, x + 126.0f, y, 19.0f, PAST_WIDTH - 170.0f, pastWhite);
        row++;
    }
    if (!count) {
        Ovl_Text("Todav\xED" "a no hay nada", x + PAST_WIDTH * 0.5f, PAST_Y + 330.0f, 22.0f, 0.5f, pastGray);
    } else if (count > PAST_ROWS) {
        const float room = PAST_PITCH * PAST_ROWS;

        Ovl_Box(x + PAST_WIDTH - 22.0f, PAST_Y + 90.0f, 4.0f, room, pastButton);
        Ovl_Box(
            x + PAST_WIDTH - 22.0f, PAST_Y + 90.0f + room * m_top / count, 4.0f, room * PAST_ROWS / count, pastGold
        );
    }
    Ovl_Text("Lo m\xE1s nuevo est\xE1 arriba", x + 28.0f, PAST_Y + PAST_HEIGHT - 28.0f, 17.0f, 0.0f, pastGray);
    re.SetColor(NULL);
}

static UIWidgetContainer *noticesContainer;
static UINoticesPanel    *noticesPanel;

static void UI_Notices_f(void)
{
    Menu *current = menuManager.CurrentMenu();

    if (!noticesContainer || (current && !str::cmp(current->m_name, NOTICES_MENU))) {
        return;
    }

    noticesContainer->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    noticesPanel->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    noticesPanel->Opened();
    UI_PushMenu(NOTICES_MENU);
}

// Before uWinMan.CreateMenus, which makes a menu of each container
void UI_CreateNotices(void)
{
    noticesContainer = new UIWidgetContainer;
    noticesContainer->setName(NOTICES_MENU);
    noticesContainer->setAlwaysOnBottom(true);
    noticesContainer->InitFrame(NULL, 0, 0, uid.vidWidth, uid.vidHeight, 0);
    noticesContainer->setBackgroundColor(UClear, true);
    noticesContainer->setBorderStyle(border_none);

    noticesPanel = new UINoticesPanel;
    noticesPanel->InitFrame(noticesContainer, 0, 0, uid.vidWidth, uid.vidHeight, 0);

    Cmd_AddCommand("notificaciones", UI_Notices_f);
}

void UI_ShutdownNotices(void)
{
    // the windows are deleted with the rest of the interface
    noticesContainer = NULL;
    noticesPanel     = NULL;
    Cmd_RemoveCommand("notificaciones");
}
