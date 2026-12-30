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
// Editor of the HUD. Everything is saved at once, there is nothing to apply.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_uimainmenu.h"
#include "cl_uihud.h"
#include "cl_hud.h"
#include "cl_minimap.h"
#include "cl_notices.h"

#define HUD_MENU     "ovl_hud"
#define PANEL_WIDTH  640.0f
#define PANEL_HEIGHT 438.0f
#define PANEL_Y      262.0f
#define ROW_Y        88.0f
#define ROW_HEIGHT   32.0f
#define LIST_WIDTH   250.0f
#define SNAP         9.0f

static const vec4_t hudWhite  = {0.94f, 0.94f, 0.91f, 1.0f};
static const vec4_t hudCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t hudGray   = {0.66f, 0.65f, 0.61f, 1.0f};
static const vec4_t hudPanel  = {1.0f, 1.0f, 1.0f, 0.96f};
static const vec4_t hudLine   = {0.50f, 0.45f, 0.36f, 0.55f};
static const vec4_t hudTrack  = {0.30f, 0.29f, 0.27f, 1.0f};
static const vec4_t hudGold   = {0.94f, 0.72f, 0.27f, 1.0f};
static const vec4_t hudButton = {0.17f, 0.17f, 0.17f, 1.0f};
static const vec4_t hudHover  = {0.27f, 0.26f, 0.24f, 1.0f};
static const vec4_t hudBlack  = {0.05f, 0.04f, 0.03f, 1.0f};
static const vec4_t hudEdge   = {0.95f, 0.94f, 0.90f, 0.55f};

typedef enum {
    EDIT_PART, // one for each part
    EDIT_VISIBLE = HUD_NUM_PARTS,
    EDIT_SCALE,
    EDIT_ALPHA,
    EDIT_MAP, // only for the compass
    EDIT_RESET,
    EDIT_RESET_ALL,
    EDIT_CLOSE,
    EDIT_NUM
} hudControl_t;

static float Edit_X(void)
{
    return (Ovl_Width() - PANEL_WIDTH) * 0.5f;
}

static UIRect2D Edit_Area(int control)
{
    const float x     = Edit_X();
    const float right = x + LIST_WIDTH + 44.0f;
    const float width = PANEL_WIDTH - LIST_WIDTH - 70.0f;

    switch (control) {
    case EDIT_PART:
        return UIRect2D(0.0f, 0.0f, 0.0f, 0.0f);
    case EDIT_VISIBLE:
        return UIRect2D(right, PANEL_Y + 130.0f, 200.0f, 34.0f);
    case EDIT_SCALE:
        return UIRect2D(right, PANEL_Y + 194.0f, width, 34.0f);
    case EDIT_ALPHA:
        return UIRect2D(right, PANEL_Y + 262.0f, width, 34.0f);
    case EDIT_MAP:
        return UIRect2D(right + 208.0f, PANEL_Y + 130.0f, width - 208.0f, 34.0f);
    case EDIT_RESET:
        return UIRect2D(right, PANEL_Y + 322.0f, width, 38.0f);
    case EDIT_RESET_ALL:
        return UIRect2D(right, PANEL_Y + 378.0f, width * 0.5f - 6.0f, 38.0f);
    case EDIT_CLOSE:
        return UIRect2D(right + width * 0.5f + 6.0f, PANEL_Y + 378.0f, width * 0.5f - 6.0f, 38.0f);
    default:
        return UIRect2D(x + 20.0f, PANEL_Y + ROW_Y + ROW_HEIGHT * 1.14f * (control - 1), LIST_WIDTH, ROW_HEIGHT);
    }
}

static int Edit_ControlAt(float x, float y, int part)
{
    const UIPoint2D pos(x / Ovl_Scale(), y / Ovl_Scale());

    for (int i = EDIT_PART + 1; i < EDIT_NUM; i++) {
        if (Edit_Area(i).contains(pos) && (i >= EDIT_VISIBLE || HUD_PartUsed(i)) && (i != EDIT_MAP || part == HUD_COMPASS)) {
            return i;
        }
    }
    return -1;
}

static qboolean Edit_InPanel(float x, float y)
{
    const UIPoint2D pos(x / Ovl_Scale(), y / Ovl_Scale());

    return (qboolean)UIRect2D(Edit_X(), PANEL_Y, PANEL_WIDTH, PANEL_HEIGHT).contains(pos);
}

// The smallest one, as the messages take most of the width
static int Edit_PartAt(float x, float y)
{
    int   best = HUD_NONE;
    float size = 0.0f;

    for (int i = 1; i < HUD_NUM_PARTS; i++) {
        const hudRect_t rect = HUD_Placed(i);

        if (HUD_PartUsed(i) && HUD_Get(i).visible && x >= rect.x && x < rect.x + rect.w && y >= rect.y && y < rect.y + rect.h
            && (!best || rect.w * rect.h < size)) {
            best = i;
            size = rect.w * rect.h;
        }
    }
    return best;
}

CLASS_DECLARATION(UIWidget, UIHudEditor, NULL) {
    {&W_LeftMouseDown,    &UIHudEditor::Pressed },
    {&W_LeftMouseDragged, &UIHudEditor::Dragged },
    {&W_LeftMouseUp,      &UIHudEditor::Released},
    {NULL,                NULL                  }
};

UIHudEditor::UIHudEditor()
{
    setBackgroundColor(UClear, true);
    setBorderStyle(border_none);
    AllowActivate(true);
    m_part = HUD_HEALTH;
    Opened();
}

void UIHudEditor::Opened(void)
{
    m_held   = -1;
    m_moving = false;
}

void UIHudEditor::MoveSlider(float x)
{
    const UIRect2D area     = Edit_Area(m_held);
    const float    fraction = Q_clamp_float((x / Ovl_Scale() - area.pos.x) / area.size.width, 0.0f, 1.0f);
    hudSettings_t  settings = HUD_Get(m_part);

    // in steps of 5
    if (m_held == EDIT_SCALE) {
        settings.scale = (int)((HUD_SCALE_MIN + fraction * (HUD_SCALE_MAX - HUD_SCALE_MIN)) / 5.0f + 0.5f) * 5;
    } else {
        settings.alpha = (int)((HUD_ALPHA_MIN + fraction * (100 - HUD_ALPHA_MIN)) / 5.0f + 0.5f) * 5;
    }
    HUD_Set(m_part, settings);
}

void UIHudEditor::Pressed(Event *ev)
{
    const float x = ev->GetFloat(1);
    const float y = ev->GetFloat(2);

    m_moving = false;
    m_held   = Edit_ControlAt(x, y, m_part);

    if (m_held > EDIT_PART && m_held < EDIT_VISIBLE) {
        m_part = m_held;
    } else if (m_held == EDIT_SCALE || m_held == EDIT_ALPHA) {
        MoveSlider(x);
    } else if (m_held < 0 && !Edit_InPanel(x, y)) {
        const int part = Edit_PartAt(x, y);

        if (part) {
            const hudRect_t rect = HUD_Placed(part);

            m_part    = part;
            m_moving  = true;
            m_grab[0] = x - rect.x;
            m_grab[1] = y - rect.y;
        }
    }
}

void UIHudEditor::Dragged(Event *ev)
{
    if (m_held == EDIT_SCALE || m_held == EDIT_ALPHA) {
        MoveSlider(ev->GetFloat(1));
    } else if (m_moving) {
        const hudRect_t rect = HUD_Placed(m_part);
        const float     snap = SNAP * Ovl_Scale();
        const float     left = (uid.vidWidth - rect.w) * 0.5f;
        float           x    = ev->GetFloat(1) - m_grab[0];
        const float     y    = ev->GetFloat(2) - m_grab[1];

        if (fabs(x - left) < snap) {
            x = left;
        }
        HUD_MoveTo(m_part, x, y);
    }
}

void UIHudEditor::Released(Event *ev)
{
    const int held = m_held;

    m_held   = -1;
    m_moving = false;
    if (held < 0 || held != Edit_ControlAt(ev->GetFloat(1), ev->GetFloat(2), m_part)) {
        return;
    }

    if (held == EDIT_VISIBLE) {
        hudSettings_t settings = HUD_Get(m_part);

        settings.visible = !settings.visible;
        HUD_Set(m_part, settings);
    } else if (held == EDIT_MAP) {
        Cvar_Set(Minimap_Cvar()->name, Minimap_Cvar()->integer ? "0" : "1");
        HUD_Forget(HUD_COMPASS);
    } else if (held == EDIT_RESET) {
        HUD_Reset(m_part);
    } else if (held == EDIT_RESET_ALL) {
        for (int i = 1; i < HUD_NUM_PARTS; i++) {
            HUD_Reset(i);
        }
    } else if (held == EDIT_CLOSE) {
        Cbuf_AddText("popmenu 0\n");
    }
}

qboolean UIHudEditor::KeyEvent(int key, unsigned int time)
{
    const hudRect_t rect = HUD_Placed(m_part);
    const float     step = Q_max(1.0f, Ovl_Scale() * 2.0f);
    hudSettings_t   settings;

    switch (key) {
    case K_LEFTARROW:
        HUD_MoveTo(m_part, rect.x - step, rect.y);
        return qtrue;
    case K_RIGHTARROW:
        HUD_MoveTo(m_part, rect.x + step, rect.y);
        return qtrue;
    case K_UPARROW:
        HUD_MoveTo(m_part, rect.x, rect.y - step);
        return qtrue;
    case K_DOWNARROW:
        HUD_MoveTo(m_part, rect.x, rect.y + step);
        return qtrue;
    case K_MWHEELUP:
    case K_MWHEELDOWN:
        settings = HUD_Get(m_part);
        settings.scale =
            Q_clamp_int(settings.scale + (key == K_MWHEELUP ? 5 : -5), HUD_SCALE_MIN, HUD_SCALE_MAX);
        HUD_Set(m_part, settings);
        return qtrue;
    default:
        return qfalse;
    }
}

void UIHudEditor::DrawPart(int part, qboolean lit)
{
    const float     unit  = 1.0f / Ovl_Scale();
    const hudRect_t rect  = HUD_Placed(part);
    const float     x     = rect.x * unit;
    const float     y     = rect.y * unit;
    const float     w     = rect.w * unit;
    const float     h     = rect.h * unit;
    const float    *color = part == m_part ? hudGold : lit ? hudWhite : hudEdge;
    const float     thick = part == m_part ? 2.0f : 1.0f;
    const float     label = Ovl_TextWidth(HUD_PartName(part), 16.0f) + 14.0f;

    Ovl_Box(x, y, w, thick, color);
    Ovl_Box(x, y + h - thick, w, thick, color);
    Ovl_Box(x, y, thick, h, color);
    Ovl_Box(x + w - thick, y, thick, h, color);
    Ovl_Box(x + w - label, y + h - 22.0f, label, 22.0f, part == m_part ? hudGold : hudButton);
    Ovl_Text(HUD_PartName(part), x + w - label * 0.5f, y + h - 11.0f, 16.0f, 0.5f, part == m_part ? hudBlack : hudWhite);
}

static void Edit_DrawButton(int control, const char *label, int hover)
{
    const UIRect2D area = Edit_Area(control);

    Ovl_Frame(
        OVL_ART "relleno", area.pos.x, area.pos.y, area.size.width, area.size.height, 8.0f, hover == control ? hudHover : hudButton
    );
    Ovl_Text(label, area.pos.x + area.size.width * 0.5f, area.pos.y + area.size.height * 0.5f, 19.0f, 0.5f, hudWhite);
}

static void Edit_DrawSlider(int control, const char *label, int value, int min, int max, int hover)
{
    const UIRect2D area   = Edit_Area(control);
    const float    y      = area.pos.y + area.size.height * 0.5f;
    const float    filled = area.size.width * (value - min) / (max - min);

    Ovl_Text(label, area.pos.x, area.pos.y - 8.0f, 19.0f, 0.0f, hudWhite);
    Ovl_Text(va("%i%%", value), area.pos.x + area.size.width, area.pos.y - 8.0f, 19.0f, 1.0f, hudCream);
    Ovl_Box(area.pos.x, y - 2.5f, area.size.width, 5.0f, hudTrack);
    Ovl_Box(area.pos.x, y - 2.5f, filled, 5.0f, hudGold);
    Ovl_Box(area.pos.x + filled - 5.0f, y - 10.0f, 10.0f, 20.0f, hover == control ? hudWhite : hudCream);
}

static void Edit_DrawCheck(float x, float y, qboolean checked)
{
    Ovl_Box(x, y - 10.0f, 20.0f, 20.0f, hudTrack);
    Ovl_Box(x + 2.0f, y - 8.0f, 16.0f, 16.0f, hudButton);
    if (checked) {
        Ovl_Box(x + 5.0f, y - 5.0f, 10.0f, 10.0f, hudGold);
    }
}

void UIHudEditor::Draw(void)
{
    const qboolean      playing  = (qboolean)(clc.state == CA_ACTIVE);
    const int           hover    = m_moving ? -1 : m_held >= 0 ? m_held : Edit_ControlAt(uid.mouseX, uid.mouseY, m_part);
    const int           over     = Edit_InPanel(uid.mouseX, uid.mouseY) ? HUD_NONE : Edit_PartAt(uid.mouseX, uid.mouseY);
    const float         x        = Edit_X();
    const hudSettings_t settings = HUD_Get(m_part);

    if (!IsActive() && !UI_ConsoleIsVisible()) {
        uWinMan.ActivateControl(this);
    }

    if (!playing) {
        UI_DrawMenuBackground();
    } else if (cge) {
        // they are not drawn under a menu
        Minimap_Draw();
        Notices_Draw();
        cge->CG_DrawTopLayer();
    }

    for (int i = 1; i < HUD_NUM_PARTS; i++) {
        if (i != m_part && HUD_PartUsed(i) && HUD_Get(i).visible) {
            DrawPart(i, (qboolean)(over == i));
        }
    }
    DrawPart(m_part, qtrue);

    Ovl_Frame(OVL_ART "panel", x, PANEL_Y, PANEL_WIDTH, PANEL_HEIGHT, 18.0f, hudPanel);
    Ovl_Text("Ajustar el HUD", x + 24.0f, PANEL_Y + 34.0f, 28.0f, 0.0f, hudCream, qtrue);
    Ovl_Text("Arrastra cada parte con el mouse", x + PANEL_WIDTH - 24.0f, PANEL_Y + 36.0f, 17.0f, 1.0f, hudGray);
    Ovl_Box(x + 24.0f, PANEL_Y + 64.0f, PANEL_WIDTH - 48.0f, 1.0f, hudLine);

    for (int i = 1; i < HUD_NUM_PARTS; i++) {
        const UIRect2D area = Edit_Area(i);
        const float    y    = area.pos.y + area.size.height * 0.5f;

        if (!HUD_PartUsed(i)) {
            continue;
        }
        if (i == m_part || hover == i) {
            Ovl_Frame(
                OVL_ART "relleno", area.pos.x, area.pos.y, area.size.width, area.size.height, 8.0f, i == m_part ? hudGold : hudHover
            );
        }
        Ovl_Text(HUD_PartName(i), area.pos.x + 12.0f, y, 19.0f, 0.0f, i == m_part ? hudBlack : hudWhite);
        if (!HUD_Get(i).visible) {
            Ovl_Text("oculto", area.pos.x + area.size.width - 10.0f, y, 15.0f, 1.0f, i == m_part ? hudBlack : hudGray);
        }
    }

    {
        const UIRect2D area = Edit_Area(EDIT_VISIBLE);

        Ovl_Text(HUD_PartName(m_part), area.pos.x, PANEL_Y + 104.0f, 23.0f, 0.0f, hudGold, qtrue);
        Edit_DrawCheck(area.pos.x, area.pos.y + 17.0f, (qboolean)settings.visible);
        if (m_part == HUD_COMPASS) {
            const UIRect2D map = Edit_Area(EDIT_MAP);

            Edit_DrawCheck(map.pos.x, map.pos.y + 17.0f, (qboolean)Minimap_Cvar()->integer);
            Ovl_Text("Minimapa", map.pos.x + 32.0f, map.pos.y + 17.0f, 19.0f, 0.0f, hudWhite);
        }
        Ovl_Text("Mostrar en la partida", area.pos.x + 32.0f, area.pos.y + 17.0f, 19.0f, 0.0f, hudWhite);
    }
    Edit_DrawSlider(EDIT_SCALE, "Tama\xF1o", settings.scale, HUD_SCALE_MIN, HUD_SCALE_MAX, hover);
    Edit_DrawSlider(EDIT_ALPHA, "Opacidad", settings.alpha, HUD_ALPHA_MIN, 100, hover);
    Edit_DrawButton(EDIT_RESET, "Restablecer esta parte", hover);
    Edit_DrawButton(EDIT_RESET_ALL, "Restablecer todo", hover);
    Edit_DrawButton(EDIT_CLOSE, "Listo", hover);
    re.SetColor(NULL);
}

static UIWidgetContainer *hudContainer;
static UIHudEditor       *hudEditor;

static void UI_HudEditor_f(void)
{
    Menu *current = menuManager.CurrentMenu();

    if (!hudContainer || (current && !str::cmp(current->m_name, HUD_MENU))) {
        return;
    }

    hudContainer->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    hudEditor->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    hudEditor->Opened();
    UI_PushMenu(HUD_MENU);
}

// Before uWinMan.CreateMenus, which makes a menu of each container
void UI_CreateHudEditor(void)
{
    hudContainer = new UIWidgetContainer;
    hudContainer->setName(HUD_MENU);
    hudContainer->setAlwaysOnBottom(true);
    hudContainer->InitFrame(NULL, 0, 0, uid.vidWidth, uid.vidHeight, 0);
    hudContainer->setBackgroundColor(UClear, true);
    hudContainer->setBorderStyle(border_none);

    hudEditor = new UIHudEditor;
    hudEditor->InitFrame(hudContainer, 0, 0, uid.vidWidth, uid.vidHeight, 0);

    Cmd_AddCommand("ajustar_hud", UI_HudEditor_f);
}

void UI_ShutdownHudEditor(void)
{
    // the windows are deleted with the rest of the interface
    hudContainer = NULL;
    hudEditor    = NULL;
    Cmd_RemoveCommand("ajustar_hud");
}
