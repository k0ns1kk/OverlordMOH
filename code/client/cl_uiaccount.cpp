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
// Panel of the account of Overlord.

#include "cl_ui.h"
#include "cl_uidraw.h"
#include "cl_uimainmenu.h"
#include "cl_uiaccount.h"
#include "cl_account.h"

#define ACCOUNT_MENU "ovl_cuenta"
#define ACC_WIDTH    680.0f
#define ACC_HEIGHT   480.0f
#define ACC_Y        220.0f
#define ACC_PAD      34.0f

static const vec4_t accWhite  = {0.94f, 0.94f, 0.91f, 1.0f};
static const vec4_t accCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t accGray   = {0.72f, 0.70f, 0.66f, 1.0f};
static const vec4_t accPanel  = {1.0f, 1.0f, 1.0f, 0.96f};
static const vec4_t accLine   = {0.50f, 0.45f, 0.36f, 0.55f};
static const vec4_t accRow    = {0.12f, 0.125f, 0.13f, 0.92f};
static const vec4_t accGold   = {0.94f, 0.72f, 0.27f, 1.0f};
static const vec4_t accButton = {0.19f, 0.19f, 0.19f, 1.0f};
static const vec4_t accHover  = {0.29f, 0.28f, 0.26f, 1.0f};
static const vec4_t accBlack  = {0.05f, 0.04f, 0.03f, 1.0f};
static const vec4_t accOpaque = {1.0f, 1.0f, 1.0f, 1.0f};

enum {
    ACC_CONNECT,
    ACC_PAGE,
    ACC_CANCEL,
    ACC_PICTURE,
    ACC_PICTURES,
    ACC_SIGN_OUT,
    ACC_CLOSE,
    ACC_NUM_CONTROLS
};

static float Acc_X(void)
{
    return (Ovl_Width() - ACC_WIDTH) * 0.5f;
}

static qboolean Acc_Shown(int control)
{
    const accountState_t state = Account_Info().state;

    switch (control) {
    case ACC_CONNECT:
        return (qboolean)(state == ACCOUNT_NONE);
    case ACC_PAGE:
        return (qboolean)(state == ACCOUNT_WAITING);
    case ACC_CANCEL:
        return (qboolean)(state == ACCOUNT_WAITING || state == ACCOUNT_ASKING);
    case ACC_PICTURE:
    case ACC_PICTURES:
    case ACC_SIGN_OUT:
        return (qboolean)(state == ACCOUNT_SIGNED);
    default:
        return qtrue;
    }
}

static UIRect2D Acc_Area(int control)
{
    const float left   = Acc_X() + ACC_PAD;
    const float right  = Acc_X() + ACC_WIDTH - ACC_PAD;
    const float bottom = ACC_Y + ACC_HEIGHT - 66.0f;

    switch (control) {
    case ACC_CONNECT:
        return UIRect2D(left, ACC_Y + 300.0f, 330.0f, 54.0f);
    case ACC_PAGE:
        return UIRect2D(left, bottom, 250.0f, 42.0f);
    case ACC_CANCEL:
        return UIRect2D(left + 262.0f, bottom, 130.0f, 42.0f);
    case ACC_PICTURE:
        return UIRect2D(left + 150.0f, ACC_Y + 204.0f, 200.0f, 42.0f);
    case ACC_PICTURES:
        return UIRect2D(left, ACC_Y + 354.0f, 420.0f, 36.0f);
    case ACC_SIGN_OUT:
        return UIRect2D(left, bottom, 170.0f, 42.0f);
    default:
        return UIRect2D(right - 130.0f, bottom, 130.0f, 42.0f);
    }
}

static int Acc_ControlAt(float x, float y)
{
    const UIPoint2D pos(x / Ovl_Scale(), y / Ovl_Scale());

    for (int i = 0; i < ACC_NUM_CONTROLS; i++) {
        if (Acc_Shown(i) && Acc_Area(i).contains(pos)) {
            return i;
        }
    }
    return -1;
}

void UI_DrawOwnPicture(float x, float y, float size)
{
    const qhandle_t picture = Account_OwnPicture();
    const float     scale   = Ovl_Scale();
    const float     inner   = size * 0.86f;

    if (picture) {
        re.SetColor(accOpaque);
        re.DrawStretchPic(
            (x - inner * 0.5f) * scale, (y - inner * 0.5f) * scale, inner * scale, inner * scale, 0, 0, 1, 1, picture
        );
    } else {
        const char *name     = Account_Info().name;
        const char  first[2] = {*name ? (char)toupper((unsigned char)*name) : '?', 0};

        Ovl_Text(first, x, y, size * 0.5f, 0.5f, accCream, qtrue);
    }
    Ovl_Pic(OVL_ART "mapa-aro", x - size * 0.5f, y - size * 0.5f, size, size, accOpaque);
}

CLASS_DECLARATION(UIWidget, UIAccountPanel, NULL) {
    {&W_LeftMouseDown, &UIAccountPanel::Pressed },
    {&W_LeftMouseUp,   &UIAccountPanel::Released},
    {NULL,             NULL                     }
};

UIAccountPanel::UIAccountPanel()
{
    setBackgroundColor(UClear, true);
    setBorderStyle(border_none);
    AllowActivate(true);
    m_held = -1;
}

void UIAccountPanel::Pressed(Event *ev)
{
    m_held = Acc_ControlAt(ev->GetFloat(1), ev->GetFloat(2));
}

void UIAccountPanel::Released(Event *ev)
{
    const int held = m_held;

    m_held = -1;
    if (held >= 0 && held == Acc_ControlAt(ev->GetFloat(1), ev->GetFloat(2))) {
        Activate(held);
    }
}

void UIAccountPanel::Activate(int control)
{
    switch (control) {
    case ACC_CONNECT:
        Account_Connect();
        break;
    case ACC_PAGE:
        Account_OpenCodePage();
        break;
    case ACC_CANCEL:
        Account_Cancel();
        break;
    case ACC_PICTURE:
        Account_OpenAccountPage();
        break;
    case ACC_PICTURES:
        Cvar_SetValue("ui_playerPictures", !Account_PicturesCvar()->integer);
        break;
    case ACC_SIGN_OUT:
        Account_SignOut();
        break;
    case ACC_CLOSE:
        Cbuf_AddText("popmenu 0\n");
        break;
    }
}

static const char *Acc_Label(int control)
{
    static const char *const labels[ACC_NUM_CONTROLS] = {
        "Conectar con Overlord", "Abrir la p\xE1gina otra vez", "Cancelar", "Cambiar imagen", "", "Cerrar sesi\xF3n", "Volver"
    };

    return labels[control];
}

static void Acc_DrawStats(const playerStats_t *stats, float x, float y, float w)
{
    static const char *const names[4] = {"Partidas", "Ganadas", "Frags por partida", "Mejor partida"};
    char                     values[4][16];

    Ovl_Frame(OVL_ART "relleno", x, y, w, 76.0f, 10.0f, accRow);
    if (!stats || !stats->matches) {
        Ovl_Text(
            stats ? "Todav\xED" "a no tienes partidas registradas en Overlord" : "Buscando tus partidas...",
            x + w * 0.5f, y + 38.0f, 19.0f, 0.5f, accGray
        );
        return;
    }
    Com_sprintf(values[0], sizeof(values[0]), "%i", stats->matches);
    Com_sprintf(values[1], sizeof(values[1]), "%i%%", stats->winPercent);
    if (stats->average == PLAYER_NO_AVERAGE) {
        Q_strncpyz(values[2], "-", sizeof(values[2]));
        Q_strncpyz(values[3], "-", sizeof(values[3]));
    } else {
        Com_sprintf(
            values[2], sizeof(values[2]), "%s%i,%i", stats->average < 0 ? "-" : "", abs(stats->average) / 10, abs(stats->average) % 10
        );
        Com_sprintf(values[3], sizeof(values[3]), "%i", stats->best);
    }
    for (int i = 0; i < 4; i++) {
        const float middle = x + w * (i + 0.5f) / 4.0f;

        Ovl_Text(values[i], middle, y + 28.0f, 29.0f, 0.5f, i == 1 ? accGold : accWhite, qtrue);
        Ovl_Text(names[i], middle, y + 57.0f, 16.0f, 0.5f, accGray);
    }
}

void UIAccountPanel::Draw(void)
{
    const accountInfo_t info   = Account_Info();
    const float         x      = Acc_X();
    const float         left   = x + ACC_PAD;
    const float         room   = ACC_WIDTH - 2.0f * ACC_PAD;
    const float         middle = x + ACC_WIDTH * 0.5f;
    const int           hover  = Acc_ControlAt(uid.mouseX, uid.mouseY);

    if (!IsActive() && !UI_ConsoleIsVisible()) {
        uWinMan.ActivateControl(this);
    }
    if (clc.state != CA_ACTIVE) {
        UI_DrawMenuBackground();
    }

    Ovl_Frame(OVL_ART "panel", x, ACC_Y, ACC_WIDTH, ACC_HEIGHT, 18.0f, accPanel);
    Ovl_Text("Cuenta de Overlord", left, ACC_Y + 40.0f, 32.0f, 0.0f, accCream, qtrue);
    Ovl_Box(left, ACC_Y + 72.0f, room, 1.0f, accLine);

    switch (info.state) {
    case ACCOUNT_NONE:
        Ovl_TextWrap(
            "Conecta tu cuenta para que los dem\xE1s jugadores vean tu nombre y tu imagen, y para ver los de ellos.",
            left, ACC_Y + 108.0f, 21.0f, room, 28.0f, accWhite
        );
        Ovl_TextWrap(
            "Se abre la p\xE1gina de Overlord en tu navegador. El juego nunca te pide la contrase\xF1" "a. Mientras est\xE9s "
            "conectado, Overlord sabr\xE1 en qu\xE9 servidor juegas.",
            left, ACC_Y + 186.0f, 18.0f, room, 25.0f, accGray
        );
        Ovl_Text(info.message, left, ACC_Y + 382.0f, 19.0f, 0.0f, accGold);
        break;
    case ACCOUNT_ASKING:
        Ovl_Text("Conectando con Overlord...", middle, ACC_Y + 220.0f, 23.0f, 0.5f, accWhite);
        break;
    case ACCOUNT_WAITING:
        Ovl_Text("Revisa que la p\xE1gina muestre este mismo c\xF3" "digo y acepta:", left, ACC_Y + 108.0f, 21.0f, 0.0f, accWhite);
        Ovl_Frame(OVL_ART "relleno", left, ACC_Y + 140.0f, room, 100.0f, 10.0f, accRow);
        Ovl_Text(info.code, middle, ACC_Y + 190.0f, 58.0f, 0.5f, accGold, qtrue);
        Ovl_Text(
            va("Vence en %i:%02i", info.seconds / 60, info.seconds % 60), left, ACC_Y + 268.0f, 19.0f, 0.0f, accGray
        );
        Ovl_TextWrap(
            "Al aceptar, vuelve al juego: tu nombre aparece solo en unos segundos. No compartas el c\xF3" "digo.",
            left, ACC_Y + 304.0f, 19.0f, room, 26.0f, accGray
        );
        break;
    case ACCOUNT_SIGNED:
        UI_DrawOwnPicture(left + 62.0f, ACC_Y + 168.0f, 124.0f);
        Ovl_TextFit(info.name, left + 150.0f, ACC_Y + 126.0f, 30.0f, room - 150.0f, accWhite);
        Ovl_Text(va("Conectado con Overlord  \xB7  %s", info.id), left + 150.0f, ACC_Y + 164.0f, 18.0f, 0.0f, accGray);
        Acc_DrawStats(info.stats, left, ACC_Y + 262.0f, room);
        break;
    }

    for (int i = 0; i < ACC_NUM_CONTROLS; i++) {
        const UIRect2D area = Acc_Area(i);
        const float    cy   = area.pos.y + area.size.height * 0.5f;
        const qboolean main = (qboolean)(i == ACC_CONNECT);

        if (!Acc_Shown(i)) {
            continue;
        }
        if (i == ACC_PICTURES) {
            Ovl_Frame(OVL_ART "relleno", area.pos.x, cy - 11.0f, 22.0f, 22.0f, 5.0f, hover == i ? accHover : accButton);
            if (Account_PicturesCvar()->integer) {
                Ovl_Frame(OVL_ART "relleno", area.pos.x + 5.0f, cy - 6.0f, 12.0f, 12.0f, 3.0f, accGold);
            }
            Ovl_Text("Ver las im\xE1genes de los dem\xE1s jugadores", area.pos.x + 34.0f, cy, 19.0f, 0.0f, accWhite);
            continue;
        }
        Ovl_Frame(
            OVL_ART "relleno",
            area.pos.x,
            area.pos.y,
            area.size.width,
            area.size.height,
            8.0f,
            main ? (hover == i ? accCream : accGold) : hover == i ? accHover : accButton
        );
        Ovl_Text(
            Acc_Label(i), area.pos.x + area.size.width * 0.5f, cy, main ? 23.0f : 19.0f, 0.5f, main ? accBlack : accWhite, main
        );
    }
    re.SetColor(NULL);
}

static UIWidgetContainer *accountContainer;
static UIAccountPanel    *accountPanel;

static void UI_Account_f(void)
{
    Menu *current = menuManager.CurrentMenu();

    if (!accountContainer || (current && !str::cmp(current->m_name, ACCOUNT_MENU))) {
        return;
    }

    accountContainer->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    accountPanel->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    Account_Refresh();
    UI_PushMenu(ACCOUNT_MENU);
}

// Before uWinMan.CreateMenus, which makes a menu of each container
void UI_CreateAccount(void)
{
    accountContainer = new UIWidgetContainer;
    accountContainer->setName(ACCOUNT_MENU);
    accountContainer->setAlwaysOnBottom(true);
    accountContainer->InitFrame(NULL, 0, 0, uid.vidWidth, uid.vidHeight, 0);
    accountContainer->setBackgroundColor(UClear, true);
    accountContainer->setBorderStyle(border_none);

    accountPanel = new UIAccountPanel;
    accountPanel->InitFrame(accountContainer, 0, 0, uid.vidWidth, uid.vidHeight, 0);

    Cmd_AddCommand("cuenta", UI_Account_f);
}

void UI_ShutdownAccount(void)
{
    // the windows are deleted with the rest of the interface
    accountContainer = NULL;
    accountPanel     = NULL;
    Cmd_RemoveCommand("cuenta");
}
