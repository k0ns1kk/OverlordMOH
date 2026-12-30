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
// Choice of the team and of the weapon, with the models of the game.

#include "cl_ui.h"
#include "cl_invrender.h"
#include "cl_uidraw.h"
#include "cl_uimainmenu.h"
#include "cl_uiloading.h"
#include "cl_uiselect.h"

#define SELECT_MENU  "ovl_seleccion"
#define NUM_WEAPONS  6
#define TEAM_WIDTH   440.0f
#define TEAM_HEIGHT  600.0f
#define TEAM_Y       150.0f
#define CARD_WIDTH   352.0f
#define CARD_HEIGHT  286.0f
#define CARD_GAP     24.0f
#define CARDS_Y      150.0f
#define BUTTONS_Y    790.0f

static const vec4_t selWhite  = {0.96f, 0.95f, 0.91f, 1.0f};
static const vec4_t selCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t selGray   = {0.72f, 0.70f, 0.66f, 1.0f};
static const vec4_t selGold   = {0.94f, 0.72f, 0.27f, 1.0f};
static const vec4_t selBlack  = {0.05f, 0.04f, 0.03f, 1.0f};
static const vec4_t selPanel  = {1.0f, 1.0f, 1.0f, 0.95f};
static const vec4_t selButton = {0.16f, 0.16f, 0.16f, 1.0f};
static const vec4_t selLine   = {0.55f, 0.49f, 0.39f, 0.60f};
static const vec4_t selAllies = {0.42f, 0.62f, 0.86f, 1.0f};
static const vec4_t selAxis   = {0.86f, 0.38f, 0.33f, 1.0f};
static const vec4_t selMark   = {1.0f, 1.0f, 1.0f, 0.55f};
static const vec4_t selFull   = {1.0f, 1.0f, 1.0f, 1.0f};

typedef struct {
    const char *name;
    const char *model;
    const char *ammo;
} selectWeapon_t;

static const struct {
    const char    *kind;
    const char    *command;
    int            banned; // flag of the server
    selectWeapon_t team[2];
} selectWeapons[NUM_WEAPONS] = {
    {"Rifle",
     "rifle", DF_WEAPON_NO_RIFLE,
     {{"M1 Garand", "m1_garand", "8 balas, semiautom\xE1tico"}, {"Mauser KAR 98K", "kar98", "5 balas, cerrojo"}}},
    {"Francotirador",
     "sniper", DF_WEAPON_NO_SNIPER,
     {{"Springfield '03", "springfield", "5 balas, mira telesc\xF3pica"},
      {"KAR 98 con mira", "kar98sniper", "5 balas, mira telesc\xF3pica"}}},
    {"Subfusil",
     "smg", DF_WEAPON_NO_SMG,
     {{"Thompson", "thompsonsmg", "30 balas, autom\xE1tico"}, {"MP40", "mp40", "32 balas, autom\xE1tico"}}},
    {"Ametralladora",
     "mg", DF_WEAPON_NO_MG,
     {{"BAR", "bar", "20 balas, autom\xE1tica"}, {"StG 44", "mp44", "30 balas, autom\xE1tica"}}},
    {"Antitanque",
     "heavy", DF_WEAPON_NO_ROCKET,
     {{"Bazooka", "bazooka", "1 cohete por carga"}, {"Panzerschreck", "panzerschreck", "1 cohete por carga"}}},
    {"Escopeta",
     "shotgun", DF_WEAPON_NO_SHOTGUN,
     {{"Escopeta", "shotgun", "5 cartuchos"}, {"Escopeta", "shotgun", "5 cartuchos"}}},
};

typedef enum {
    SEL_ALLIES,
    SEL_AXIS,
    SEL_AUTO,
    SEL_SPECTATE,
    SEL_WEAPON,
    SEL_TEAM,
    SEL_BACK
} selectAction_t;

typedef struct {
    selectAction_t action;
    int            value;
    const char    *label;
    UIRect2D       area;
} selectControl_t;

static selectControl_t selectControls[16];
static int             numSelectControls;
static qboolean        selectWeapon;   // the weapons, or else the teams
static int             selectTeam = 0; // the last one that was asked for: 0 for the allies
static int             selectTeamTime; // when it was asked for
static int             selectLast[2] = {-1, -1}; // weapon

static void Select_Add(selectAction_t action, int value, const char *label, float x, float y, float w, float h)
{
    selectControl_t *control = &selectControls[numSelectControls++];

    control->action = action;
    control->value  = value;
    control->label  = label;
    control->area   = UIRect2D(x, y, w, h);
}

static const char *Select_ServerValue(const char *key)
{
    return Info_ValueForKey(CL_ConfigString(CS_SERVERINFO), key);
}

static int Select_Team(void)
{
    const int team = cl.snap.ps.stats[STAT_TEAM];

    // The server takes a moment to answer
    if (selectTeamTime && Sys_Milliseconds() - selectTeamTime < 1000) {
        return selectTeam;
    }
    return team == TEAM_ALLIES ? 0 : team == TEAM_AXIS ? 1 : selectTeam;
}

static int Select_CountTeam(int team)
{
    int count = 0;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        const char *info = CL_ConfigString(CS_PLAYERS + i);

        if (*info && *Info_ValueForKey(info, "name") && atoi(Info_ValueForKey(info, "team")) == team) {
            count++;
        }
    }
    return count;
}

static qboolean Select_Banned(int weapon)
{
    return (qboolean)((atoi(Select_ServerValue("dmflags")) & selectWeapons[weapon].banned) != 0);
}

static void Select_Build(void)
{
    const float middle = Ovl_Width() * 0.5f;

    numSelectControls = 0;
    if (selectWeapon) {
        const float left = middle - CARD_WIDTH * 1.5f - CARD_GAP;

        for (int i = 0; i < NUM_WEAPONS; i++) {
            Select_Add(
                SEL_WEAPON,
                i,
                NULL,
                left + (CARD_WIDTH + CARD_GAP) * (i % 3),
                CARDS_Y + (CARD_HEIGHT + CARD_GAP) * (i / 3),
                CARD_WIDTH,
                CARD_HEIGHT
            );
        }
        Select_Add(SEL_TEAM, 0, "Cambiar de equipo", middle - 250.0f, BUTTONS_Y, 240.0f, 54.0f);
        Select_Add(SEL_BACK, 0, "Volver", middle + 10.0f, BUTTONS_Y, 240.0f, 54.0f);
    } else {
        Select_Add(SEL_ALLIES, 0, NULL, middle - TEAM_WIDTH - 20.0f, TEAM_Y, TEAM_WIDTH, TEAM_HEIGHT);
        Select_Add(SEL_AXIS, 1, NULL, middle + 20.0f, TEAM_Y, TEAM_WIDTH, TEAM_HEIGHT);
        Select_Add(SEL_AUTO, 0, "3  Autom\xE1tico", middle - 380.0f, BUTTONS_Y, 240.0f, 54.0f);
        Select_Add(SEL_SPECTATE, 0, "4  Espectador", middle - 120.0f, BUTTONS_Y, 240.0f, 54.0f);
        Select_Add(SEL_BACK, 0, "Volver", middle + 140.0f, BUTTONS_Y, 240.0f, 54.0f);
    }
}

CLASS_DECLARATION(UIWidget, UISelectPanel, NULL) {
    {&W_LeftMouseDown, &UISelectPanel::Pressed },
    {&W_LeftMouseUp,   &UISelectPanel::Released},
    {NULL,             NULL                    }
};

UISelectPanel::UISelectPanel()
{
    setBackgroundColor(UClear, true);
    setBorderStyle(border_none);
    AllowActivate(true);
    m_held = -1;
}

void UISelectPanel::Opened(void)
{
    m_held = -1;
}

int UISelectPanel::ControlAt(float x, float y)
{
    const UIPoint2D pos(x / Ovl_Scale(), y / Ovl_Scale());

    Select_Build();
    for (int i = 0; i < numSelectControls; i++) {
        if (selectControls[i].area.contains(pos)) {
            return i;
        }
    }
    return -1;
}

void UISelectPanel::Pressed(Event *ev)
{
    m_held = ControlAt(ev->GetFloat(1), ev->GetFloat(2));
}

void UISelectPanel::Released(Event *ev)
{
    const int held = m_held;

    m_held = -1;
    if (held >= 0 && held == ControlAt(ev->GetFloat(1), ev->GetFloat(2))) {
        Activate(held);
    }
}

void UISelectPanel::Activate(int index)
{
    const selectControl_t control = selectControls[index];

    if (control.action == SEL_WEAPON && Select_Banned(control.value)) {
        return;
    }
    uii.Snd_PlaySound("sound/menu/apply.wav");

    if (control.action == SEL_TEAM) {
        selectWeapon = qfalse;
        return;
    }

    // The weapon comes after the team
    if (control.action == SEL_ALLIES || control.action == SEL_AXIS || control.action == SEL_AUTO) {
        selectWeapon   = qtrue;
        selectTeamTime = control.action == SEL_AUTO ? 0 : Sys_Milliseconds();
    } else {
        UI_ForceMenuOff(true);
    }

    switch (control.action) {
    case SEL_ALLIES:
    case SEL_AXIS:
        selectTeam = control.value;
        Cbuf_ExecuteText(EXEC_INSERT, control.value ? "join_team axis\n" : "join_team allies\n");
        break;
    case SEL_AUTO:
        Cbuf_ExecuteText(EXEC_INSERT, "auto_join_team\n");
        break;
    case SEL_SPECTATE:
        Cbuf_ExecuteText(EXEC_INSERT, "spectator\n");
        break;
    case SEL_WEAPON:
        selectLast[Select_Team()] = control.value;
        Cbuf_ExecuteText(EXEC_INSERT, va("primarydmweapon %s\n", selectWeapons[control.value].command));
        break;
    default:
        break;
    }
}

qboolean UISelectPanel::KeyEvent(int key, unsigned int time)
{
    const int number = key - '1';

    Select_Build();
    if (number >= 0 && number < (selectWeapon ? NUM_WEAPONS : 4)) {
        Activate(number);
        return qtrue;
    }
    return qfalse;
}

// The scene is square, as the game draws it with the same angle in both directions
void UISelectPanel::DrawModel(
    const char *model, float x, float y, float size, vec3_t angles, float distance, const char *anim
)
{
    const float     scale  = Ovl_Scale();
    const qhandle_t handle = re.RegisterModel(model);
    const qboolean  clip   = (qboolean)!strcmp(model, "models/weapons/kar98.tik");
    vec3_t          mins, maxs, origin, center;
    vec3_t          none  = {0.0f, 0.0f, 0.0f};
    vec4_t          color = {1.0f, 1.0f, 1.0f, 1.0f};

    if (!handle) {
        return;
    }

    if (strcmp(anim, "idle")) {
        // the soldiers have the feet at 0
        VectorSet(center, 0.0f, 0.0f, -50.0f);
    } else {
        // The rifle comes with a loose clip that the game hides. The other one has the same shape
        re.ModelBounds(clip ? re.RegisterModel("models/weapons/kar98sniper.tik") : handle, mins, maxs);
        for (int i = 0; i < 3; i++) {
            center[i] = -(mins[i] + maxs[i]) * 0.5f;
        }
        distance *= Q_max(maxs[0] - mins[0], Q_max(maxs[1] - mins[1], maxs[2] - mins[2])) / 0.536f;
    }
    VectorSet(origin, distance, 0.0f, 0.0f);

    CL_Draw3DModel(
        (x - size * 0.5f) * scale, (y - size * 0.5f) * scale, size * scale, size * scale, handle, origin, center, none, angles, color, anim,
        clip ? "material" : NULL
    );
    set2D();
}

static void Select_DrawCard(const UIRect2D& area, qboolean lit, qboolean chosen)
{
    Ovl_Frame(OVL_ART "panel", area.pos.x, area.pos.y, area.size.width, area.size.height, 18.0f, selPanel);
    if (lit || chosen) {
        Ovl_Frame(
            OVL_ART "borde", area.pos.x, area.pos.y, area.size.width, area.size.height, 18.0f, lit ? selGold : selLine
        );
    }
}

void UISelectPanel::DrawTeams(int hover)
{
    const int   gametype = atoi(Select_ServerValue("g_gametype"));
    const float middle   = Ovl_Width() * 0.5f;

    Ovl_Text("Elige tu equipo", middle, 74.0f, 44.0f, 0.5f, selWhite, qtrue);
    Ovl_Text(
        gametype == 1 ? "En este modo todos son rivales: el bando solo cambia el uniforme y las armas" : UI_ModeName(gametype),
        middle,
        118.0f,
        20.0f,
        0.5f,
        selGray
    );

    for (int i = 0; i < 2; i++) {
        const UIRect2D& area   = selectControls[i].area;
        const float     x      = area.pos.x;
        const float     y      = area.pos.y;
        const qboolean  lit    = (qboolean)(hover == i);
        const int       count  = Select_CountTeam(i ? TEAM_AXIS : TEAM_ALLIES);
        const float     swing  = lit ? sin(cls.realtime * 0.0016f) * 14.0f : 0.0f;
        vec3_t          angles = {0.0f, 180.0f + (i ? 14.0f : -14.0f) + swing, 0.0f};
        const char     *goal   = gametype == 4 ? UI_TeamObjective((qboolean)!i) : "";

        char            model[MAX_QPATH];

        Com_sprintf(
            model, sizeof(model), "models/player/%s.tik", Cvar_VariableString(i ? "dm_playergermanmodel" : "dm_playermodel")
        );
        Select_DrawCard(area, lit, qfalse);
        Ovl_Pic(i ? OVL_ART "marca-eje" : OVL_ART "marca-aliados", x + TEAM_WIDTH * 0.5f - 170.0f, y + 40.0f, 340.0f, 340.0f, selMark);
        DrawModel(
            model,
            x + TEAM_WIDTH * 0.5f,
            y + 214.0f,
            400.0f,
            angles,
            lit ? 190.0f : 198.0f,
            i ? "germanselectionidle" : "americanselectionidle"
        );

        Ovl_Box(x + 28.0f, y + 424.0f, TEAM_WIDTH - 56.0f, 1.0f, selLine);
        Ovl_Pic(i ? OVL_ART "redondel-eje" : OVL_ART "redondel-aliados", x + 28.0f, y + 442.0f, 52.0f, 52.0f, selFull);
        Ovl_Text(i ? "Eje" : "Aliados", x + 94.0f, y + 457.0f, 32.0f, 0.0f, i ? selAxis : selAllies, qtrue);
        Ovl_Text(
            count == 1 ? "1 jugador" : va("%i jugadores", count), x + 94.0f, y + 487.0f, 19.0f, 0.0f, selGray
        );
        Ovl_Text(va("%i", i + 1), x + TEAM_WIDTH - 28.0f, y + 466.0f, 30.0f, 1.0f, selGray, qtrue);
        Ovl_TextWrap(goal, x + 28.0f, y + 526.0f, 20.0f, TEAM_WIDTH - 56.0f, 26.0f, selCream);
    }
}

void UISelectPanel::DrawWeapons(int hover)
{
    const int   team   = Select_Team();
    const float middle = Ovl_Width() * 0.5f;

    Ovl_Text("Elige tu arma", middle, 74.0f, 44.0f, 0.5f, selWhite, qtrue);
    Ovl_Text(
        team ? "Eje: adem\xE1s llevas una Walther P38 y granadas" : "Aliados: adem\xE1s llevas una Colt 45 y granadas",
        middle,
        118.0f,
        20.0f,
        0.5f,
        selGray
    );

    for (int i = 0; i < NUM_WEAPONS; i++) {
        const UIRect2D&       area   = selectControls[i].area;
        const selectWeapon_t *weapon = &selectWeapons[i].team[team];
        const float           x      = area.pos.x;
        const float           y      = area.pos.y;
        const qboolean        banned = Select_Banned(i);
        const qboolean        lit    = (qboolean)(hover == i && !banned);
        vec3_t                angles = {0.0f, 90.0f + (lit ? sin(cls.realtime * 0.0018f) * 16.0f : 0.0f), 180.0f};

        Select_DrawCard(area, lit, (qboolean)(selectLast[team] == i));
        Ovl_Text(selectWeapons[i].kind, x + 24.0f, y + 32.0f, 20.0f, 0.0f, selGold);
        Ovl_Text(va("%i", i + 1), x + CARD_WIDTH - 24.0f, y + 32.0f, 26.0f, 1.0f, selGray, qtrue);
        DrawModel(
            va("models/weapons/%s.tik", weapon->model), x + CARD_WIDTH * 0.5f, y + 122.0f, 300.0f, angles, lit ? 1.0f : 1.08f, "idle"
        );
        Ovl_Text(weapon->name, x + 24.0f, y + 215.0f, 26.0f, 0.0f, selWhite, qtrue);
        Ovl_Text(banned ? "El servidor no permite esta arma" : weapon->ammo, x + 24.0f, y + 250.0f, 18.0f, 0.0f, banned ? selAxis : selGray);
        if (banned) {
            static const vec4_t shade = {0.03f, 0.03f, 0.03f, 0.55f};

            Ovl_Box(x + 8.0f, y + 50.0f, CARD_WIDTH - 16.0f, 140.0f, shade);
        } else if (selectLast[team] == i) {
            Ovl_Text("La \xFAltima", x + CARD_WIDTH - 24.0f, y + 250.0f, 17.0f, 1.0f, selCream);
        }
    }
}

void UISelectPanel::Draw(void)
{
    static const vec4_t shade = {0.0f, 0.0f, 0.0f, 0.62f};
    const int           hover = ControlAt(uid.mouseX, uid.mouseY);

    if (!IsActive() && !UI_ConsoleIsVisible()) {
        uWinMan.ActivateControl(this);
    }

    Ovl_Box(0.0f, 0.0f, Ovl_Width() + 4.0f, 945.0f, shade);
    if (selectWeapon) {
        DrawWeapons(hover);
    } else {
        DrawTeams(hover);
    }

    for (int i = 0; i < numSelectControls; i++) {
        const selectControl_t *control = &selectControls[i];

        if (control->label) {
            const UIRect2D& area = control->area;

            Ovl_Frame(
                OVL_ART "relleno", area.pos.x, area.pos.y, area.size.width, area.size.height, 8.0f, hover == i ? selGold : selButton
            );
            Ovl_Text(
                control->label,
                area.pos.x + area.size.width * 0.5f,
                area.pos.y + area.size.height * 0.5f,
                21.0f,
                0.5f,
                hover == i ? selBlack : selWhite
            );
        }
    }
    re.SetColor(NULL);
}

static UIWidgetContainer *selectContainer;
static UISelectPanel     *selectPanel;

qboolean UI_OpenSelect(const char *name)
{
    Menu          *current = menuManager.CurrentMenu();
    const qboolean weapon  = (qboolean)!Q_stricmpn(name, "SelectPrimaryWeapon", 19);

    if (!weapon && Q_stricmp(name, "SelectTeam") && Q_stricmp(name, "ObjSelectTeam") && Q_stricmp(name, "SelectFFAModel")) {
        return qfalse;
    }
    if (!selectContainer || !UI_ModernMenu() || clc.state != CA_ACTIVE || atoi(Select_ServerValue("g_gametype")) < 1) {
        return qfalse;
    }

    selectWeapon = weapon;
    selectPanel->Opened();
    if (current && !str::cmp(current->m_name, SELECT_MENU)) {
        return qtrue;
    }
    selectContainer->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    selectPanel->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    UI_PushMenu(SELECT_MENU);
    return qtrue;
}

// Before uWinMan.CreateMenus, which makes a menu of each container
void UI_CreateSelect(void)
{
    selectContainer = new UIWidgetContainer;
    selectContainer->setName(SELECT_MENU);
    selectContainer->setAlwaysOnBottom(true);
    selectContainer->InitFrame(NULL, 0, 0, uid.vidWidth, uid.vidHeight, 0);
    selectContainer->setBackgroundColor(UClear, true);
    selectContainer->setBorderStyle(border_none);

    selectPanel = new UISelectPanel;
    selectPanel->InitFrame(selectContainer, 0, 0, uid.vidWidth, uid.vidHeight, 0);
}

void UI_ShutdownSelect(void)
{
    // the windows are deleted with the rest of the interface
    selectContainer = NULL;
    selectPanel     = NULL;
}
