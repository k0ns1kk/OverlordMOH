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
// Panel of the visual profiles.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_uimainmenu.h"
#include "cl_uiprofiles.h"
#include "cl_profiles.h"

#define PROFILES_MENU "ovl_perfiles"
#define PRO_WIDTH     940.0f
#define PRO_HEIGHT    720.0f
#define PRO_Y         110.0f
#define PRO_PAD       28.0f
#define PRO_ROWS_Y    222.0f
#define PRO_PITCH     58.0f

static const vec4_t proWhite  = {0.94f, 0.94f, 0.91f, 1.0f};
static const vec4_t proCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t proGray   = {0.64f, 0.63f, 0.60f, 1.0f};
static const vec4_t proPanel  = {1.0f, 1.0f, 1.0f, 0.96f};
static const vec4_t proLine   = {0.50f, 0.45f, 0.36f, 0.55f};
static const vec4_t proRow    = {0.12f, 0.125f, 0.13f, 0.92f};
static const vec4_t proGold   = {0.94f, 0.72f, 0.27f, 1.0f};
static const vec4_t proButton = {0.19f, 0.19f, 0.19f, 1.0f};
static const vec4_t proHover  = {0.29f, 0.28f, 0.26f, 1.0f};
static const vec4_t proRed    = {0.62f, 0.20f, 0.16f, 1.0f};
static const vec4_t proBlack  = {0.05f, 0.04f, 0.03f, 1.0f};

enum {
    PRO_LOAD,
    PRO_REPLACE,
    PRO_DELETE,
    PRO_NUM_ACTIONS,
    PRO_SAVE = PROFILE_MAX * PRO_NUM_ACTIONS, // the ones before are three for each profile
    PRO_DEFAULTS,
    PRO_CLOSE,
    PRO_NUM_CONTROLS
};

static float Pro_X(void)
{
    return (Ovl_Width() - PRO_WIDTH) * 0.5f;
}

static UIRect2D Pro_Area(int control)
{
    const float right = Pro_X() + PRO_WIDTH - PRO_PAD;

    switch (control) {
    case PRO_SAVE:
        return UIRect2D(right - 170.0f, PRO_Y + 118.0f, 170.0f, 44.0f);
    case PRO_DEFAULTS:
        return UIRect2D(Pro_X() + PRO_PAD, PRO_Y + PRO_HEIGHT - 62.0f, 250.0f, 40.0f);
    case PRO_CLOSE:
        return UIRect2D(right - 150.0f, PRO_Y + PRO_HEIGHT - 62.0f, 150.0f, 40.0f);
    default:
        return UIRect2D(
            right - 10.0f - 122.0f * (PRO_NUM_ACTIONS - control % PRO_NUM_ACTIONS) + 6.0f,
            PRO_Y + PRO_ROWS_Y + PRO_PITCH * (control / PRO_NUM_ACTIONS) + 8.0f,
            116.0f,
            36.0f
        );
    }
}

static int Pro_ControlAt(float x, float y)
{
    const UIPoint2D pos(x / Ovl_Scale(), y / Ovl_Scale());

    for (int i = 0; i < PRO_NUM_CONTROLS; i++) {
        if (i < PRO_SAVE && i / PRO_NUM_ACTIONS >= Profiles_Count()) {
            continue;
        }
        if (Pro_Area(i).contains(pos)) {
            return i;
        }
    }
    return -1;
}

CLASS_DECLARATION(UIWidget, UIProfilesPanel, NULL) {
    {&W_LeftMouseDown, &UIProfilesPanel::Pressed },
    {&W_LeftMouseUp,   &UIProfilesPanel::Released},
    {NULL,             NULL                      }
};

UIProfilesPanel::UIProfilesPanel()
{
    setBackgroundColor(UClear, true);
    setBorderStyle(border_none);
    AllowActivate(true);
    Opened();
}

void UIProfilesPanel::Opened(void)
{
    m_name[0]    = 0;
    m_message[0] = 0;
    m_held       = -1;
    m_confirm    = -1;
}

void UIProfilesPanel::Pressed(Event *ev)
{
    m_held = Pro_ControlAt(ev->GetFloat(1), ev->GetFloat(2));
}

void UIProfilesPanel::Released(Event *ev)
{
    const int held = m_held;

    m_held = -1;
    if (held >= 0 && held == Pro_ControlAt(ev->GetFloat(1), ev->GetFloat(2))) {
        Activate(held);
    } else {
        m_confirm = -1;
    }
}

void UIProfilesPanel::Save(void)
{
    m_confirm = -1;
    if (Profiles_Find(m_name) >= 0) {
        Q_strncpyz(m_message, "Ya hay un perfil con ese nombre, usa Reemplazar", sizeof(m_message));
    } else if (Profiles_Save(m_name)) {
        Q_strncpyz(m_message, "Perfil guardado", sizeof(m_message));
        m_name[0] = 0;
    } else if (Profiles_Count() == PROFILE_MAX) {
        Q_strncpyz(m_message, "No caben m\xE1s perfiles, borra o reemplaza uno", sizeof(m_message));
    } else {
        Q_strncpyz(m_message, "Escribe un nombre para el perfil", sizeof(m_message));
    }
}

void UIProfilesPanel::Activate(int control)
{
    const int      index  = control / PRO_NUM_ACTIONS;
    const int      action = control < PRO_SAVE ? control % PRO_NUM_ACTIONS : control;
    const qboolean loses  = (qboolean)(action == PRO_REPLACE || action == PRO_DELETE || action == PRO_DEFAULTS);
    qboolean       restart = qfalse;

    m_message[0] = 0;
    if (loses && m_confirm != control) {
        m_confirm = control;
        return;
    }
    m_confirm = -1;

    switch (action) {
    case PRO_LOAD:
        restart = Profiles_Apply(index);
        Com_sprintf(m_message, sizeof(m_message), "Perfil cargado: %s", Profiles_Name(index));
        break;
    case PRO_REPLACE:
        Profiles_Save(Profiles_Name(index));
        Com_sprintf(m_message, sizeof(m_message), "%s tiene ahora los ajustes actuales", Profiles_Name(index));
        break;
    case PRO_DELETE:
        Profiles_Delete(index);
        Q_strncpyz(m_message, "Perfil borrado", sizeof(m_message));
        break;
    case PRO_SAVE:
        Save();
        break;
    case PRO_DEFAULTS:
        restart = Profiles_ApplyDefaults();
        Q_strncpyz(m_message, "Todo volvi\xF3 a los valores de f\xE1" "brica", sizeof(m_message));
        break;
    case PRO_CLOSE:
        Cbuf_AddText("popmenu 0\n");
        break;
    }

    if (restart) {
        Cbuf_ExecuteText(EXEC_INSERT, "popmenu 0\nvid_restart\n");
    }
}

qboolean UIProfilesPanel::KeyEvent(int key, unsigned int time)
{
    if (key == K_ENTER || key == K_KP_ENTER) {
        Save();
        return qtrue;
    }
    return qfalse;
}

void UIProfilesPanel::CharEvent(int ch)
{
    const int length = strlen(m_name);

    m_message[0] = 0;
    if (ch == 'h' - 'a' + 1) {
        if (length) {
            m_name[length - 1] = 0;
        }
    } else if (ch >= 32 && ch < 256 && ch != 127 && ch != '"' && ch != '\\' && ch != ';'
               && length < (int)sizeof(m_name) - 1) {
        m_name[length]     = ch;
        m_name[length + 1] = 0;
    }
}

static const char *Pro_Summary(int index)
{
    static const char *const styles[]   = {"original", "de cruz", "en T", "de punto"};
    static const char *const textures[] = {"originales", "HD", "4K"};
    const int                style      = Q_clamp_int(atoi(Profiles_Value(index, "cg_crosshairStyle")), 0, 3);
    const int                texture    = Q_clamp_int(atoi(Profiles_Value(index, "r_hdTextures")), 0, 2);
    const char              *fov        = Profiles_Value(index, "cg_fov");

    return va("Mira %s  \xB7  Visi\xF3n %i  \xB7  Texturas %s", styles[style], *fov ? atoi(fov) : 80, textures[texture]);
}

void UIProfilesPanel::Draw(void)
{
    static const char *const actions[PRO_NUM_ACTIONS] = {"Cargar", "Reemplazar", "Borrar"};
    const float              x     = Pro_X();
    const float              left  = x + PRO_PAD;
    const float              room  = PRO_WIDTH - 2.0f * PRO_PAD;
    const int                hover = Pro_ControlAt(uid.mouseX, uid.mouseY);
    const float              field = room - 184.0f;

    if (!IsActive() && !UI_ConsoleIsVisible()) {
        uWinMan.ActivateControl(this);
    }
    if (clc.state != CA_ACTIVE) {
        UI_DrawMenuBackground();
    }

    Ovl_Frame(OVL_ART "panel", x, PRO_Y, PRO_WIDTH, PRO_HEIGHT, 18.0f, proPanel);
    Ovl_Text("Perfiles visuales", left, PRO_Y + 38.0f, 32.0f, 0.0f, proCream, qtrue);
    Ovl_Text("Guardan la interfaz, la mira y los gr\xE1" "ficos", x + PRO_WIDTH - PRO_PAD, PRO_Y + 40.0f, 18.0f, 1.0f, proGray);
    Ovl_Box(left, PRO_Y + 70.0f, room, 1.0f, proLine);

    Ovl_Text("Guardar los ajustes actuales con el nombre", left, PRO_Y + 96.0f, 19.0f, 0.0f, proGray);
    Ovl_Frame(OVL_ART "relleno", left, PRO_Y + 118.0f, field, 44.0f, 8.0f, proRow);
    Ovl_Frame(OVL_ART "borde", left, PRO_Y + 118.0f, field, 44.0f, 8.0f, proLine);
    Ovl_Text(m_name, left + 16.0f, PRO_Y + 140.0f, 21.0f, 0.0f, proWhite);
    if ((cls.realtime / 500) & 1) {
        Ovl_Box(left + 17.0f + Ovl_TextWidth(m_name, 21.0f), PRO_Y + 129.0f, 2.0f, 22.0f, proGold);
    }
    Ovl_Text(m_message, left, PRO_Y + 188.0f, 19.0f, 0.0f, proGold);

    for (int i = 0; i < Profiles_Count(); i++) {
        const float    y     = PRO_Y + PRO_ROWS_Y + PRO_PITCH * i;
        const qboolean inUse = Profiles_InUse(i);

        Ovl_Frame(OVL_ART "relleno", left, y, room, PRO_PITCH - 6.0f, 8.0f, proRow);
        Ovl_Text(Profiles_Name(i), left + 16.0f, y + 17.0f, 21.0f, 0.0f, inUse ? proGold : proWhite, qtrue);
        if (inUse) {
            Ovl_Text(
                "en uso", left + 30.0f + Ovl_TextWidth(Profiles_Name(i), 21.0f, qtrue), y + 18.0f, 16.0f, 0.0f, proGray
            );
        }
        Ovl_Text(Pro_Summary(i), left + 16.0f, y + 38.0f, 16.0f, 0.0f, proGray);
    }
    if (!Profiles_Count()) {
        Ovl_Text("Todav\xED" "a no guardaste ninguno", x + PRO_WIDTH * 0.5f, PRO_Y + 380.0f, 21.0f, 0.5f, proGray);
    }

    for (int i = 0; i < PRO_NUM_CONTROLS; i++) {
        const UIRect2D area    = Pro_Area(i);
        const qboolean confirm = (qboolean)(m_confirm == i);
        const qboolean main    = (qboolean)(i == PRO_SAVE);
        const char    *label;

        if (i < PRO_SAVE && i / PRO_NUM_ACTIONS >= Profiles_Count()) {
            continue;
        }
        label = confirm             ? "\xBFSeguro?"
                : i < PRO_SAVE      ? actions[i % PRO_NUM_ACTIONS]
                : main              ? "Guardar"
                : i == PRO_DEFAULTS ? "Valores de f\xE1" "brica"
                                    : "Cerrar";
        Ovl_Frame(
            OVL_ART "relleno",
            area.pos.x,
            area.pos.y,
            area.size.width,
            area.size.height,
            8.0f,
            confirm ? proRed : main ? (hover == i ? proCream : proGold) : hover == i ? proHover : proButton
        );
        Ovl_Text(
            label,
            area.pos.x + area.size.width * 0.5f,
            area.pos.y + area.size.height * 0.5f,
            19.0f,
            0.5f,
            main ? proBlack : proWhite
        );
    }
    re.SetColor(NULL);
}

static UIWidgetContainer *profilesContainer;
static UIProfilesPanel   *profilesPanel;

static void UI_Profiles_f(void)
{
    Menu *current = menuManager.CurrentMenu();

    if (!profilesContainer || (current && !str::cmp(current->m_name, PROFILES_MENU))) {
        return;
    }

    Profiles_Load();
    profilesContainer->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    profilesPanel->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    profilesPanel->Opened();
    UI_PushMenu(PROFILES_MENU);
}

// Before uWinMan.CreateMenus, which makes a menu of each container
void UI_CreateProfiles(void)
{
    profilesContainer = new UIWidgetContainer;
    profilesContainer->setName(PROFILES_MENU);
    profilesContainer->setAlwaysOnBottom(true);
    profilesContainer->InitFrame(NULL, 0, 0, uid.vidWidth, uid.vidHeight, 0);
    profilesContainer->setBackgroundColor(UClear, true);
    profilesContainer->setBorderStyle(border_none);

    profilesPanel = new UIProfilesPanel;
    profilesPanel->InitFrame(profilesContainer, 0, 0, uid.vidWidth, uid.vidHeight, 0);

    Cmd_AddCommand("perfiles", UI_Profiles_f);
}

void UI_ShutdownProfiles(void)
{
    // the windows are deleted with the rest of the interface
    profilesContainer = NULL;
    profilesPanel     = NULL;
    Cmd_RemoveCommand("perfiles");
}
