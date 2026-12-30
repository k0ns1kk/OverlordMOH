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
// Settings panel for the crosshair, the field of view and the textures.
// The changes apply at once, so the game stays visible beside the panel. Only the textures need a button,
// because the game has to load them again.

#include "cl_ui.h"
#include "cl_uisettings.h"
#include "../qcommon/player_view.h"

#define SET_ART     "textures/ovl/marcador/"
#define SET_SCREEN  941.0f // units of the screen height
#define SET_X       28.0f
#define SET_Y       92.0f
#define SET_WIDTH   540.0f
#define SET_HEIGHT  826.0f
#define SET_PADDING 26.0f
#define SET_VALUE_X (SET_X + 226.0f) // controls begin here
#define SET_VALUE_W 288.0f

static const vec4_t setWhite  = {0.94f, 0.94f, 0.91f, 1.0f};
static const vec4_t setCream  = {0.91f, 0.86f, 0.77f, 1.0f};
static const vec4_t setGray   = {0.62f, 0.61f, 0.58f, 1.0f};
static const vec4_t setPanel  = {1.0f, 1.0f, 1.0f, 0.92f};
static const vec4_t setLine   = {0.50f, 0.45f, 0.36f, 0.55f};
static const vec4_t setTrack  = {0.30f, 0.29f, 0.27f, 1.0f};
static const vec4_t setGold   = {0.86f, 0.64f, 0.20f, 1.0f};
static const vec4_t setButton = {0.17f, 0.17f, 0.17f, 1.0f};
static const vec4_t setHover  = {0.27f, 0.26f, 0.24f, 1.0f};
static const vec4_t setBlack  = {0.0f, 0.0f, 0.0f, 1.0f};

typedef enum {
    CONTROL_STYLE,
    CONTROL_COLOR,
    CONTROL_SLIDER,
    CONTROL_CHECK,
    CONTROL_TEXTURES,
    CONTROL_APPLY,
    CONTROL_RESET,
    CONTROL_CLOSE
} controlType_t;

typedef struct {
    controlType_t type;
    const char   *label;
    int           setting; // SETTING_FOV or a crosshairSettingId_t
    float         y;       // middle, from the top of the panel
} control_t;

#define SETTING_FOV CROSSHAIR_NUM_SETTINGS

static const control_t controls[] = {
    {CONTROL_STYLE,  "Tipo",              CROSSHAIR_STYLE,     290.0f},
    {CONTROL_COLOR,  "Color",             CROSSHAIR_COLOR,     336.0f},
    {CONTROL_SLIDER, "Largo",             CROSSHAIR_LENGTH,    380.0f},
    {CONTROL_SLIDER, "Grosor",            CROSSHAIR_THICKNESS, 420.0f},
    {CONTROL_SLIDER, "Separaci\xF3n",     CROSSHAIR_GAP,       460.0f},
    {CONTROL_SLIDER, "Opacidad",          CROSSHAIR_ALPHA,     500.0f},
    {CONTROL_CHECK,  "Punto al centro",   CROSSHAIR_CENTER,    540.0f},
    {CONTROL_CHECK,  "Borde negro",       CROSSHAIR_OUTLINE,   580.0f},
    {CONTROL_SLIDER, "Campo de visi\xF3n", SETTING_FOV,        668.0f},
    {CONTROL_TEXTURES, "Texturas",        -1,                  710.0f},
    {CONTROL_APPLY,  "Aplicar texturas",  -1,                  750.0f},
    {CONTROL_RESET,  "Restablecer",       -1,                  794.0f},
    {CONTROL_CLOSE,  "Cerrar",            -1,                  794.0f},
};

static const char *const styleNames[CROSSHAIR_NUM_STYLES] = {"Original", "Cruz", "T", "Punto"};
static const char *const textureNames[] = {"Original", "HD", "4K"};

static float Set_Scale(void)
{
    return uid.vidHeight / SET_SCREEN;
}

static void Set_Box(float x, float y, float w, float h, const vec4_t color)
{
    const float scale = Set_Scale();

    re.SetColor(color);
    re.DrawBox(x * scale, y * scale, Q_max(w * scale, 1.0f), Q_max(h * scale, 1.0f));
}

// Frame whose corners keep their size
static void Set_Frame(const char *name, float x, float y, float w, float h, float corner, const vec4_t color)
{
    const float     scale  = Set_Scale();
    const qhandle_t shader = re.RegisterShaderNoMip(name);
    const float     px[4]  = {x, x + corner, x + w - corner, x + w};
    const float     py[4]  = {y, y + corner, y + h - corner, y + h};
    const float     tex[4] = {0.0f, 0.375f, 0.625f, 1.0f};

    if (!shader) {
        return;
    }

    re.SetColor(color);
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            re.DrawStretchPic(
                px[i] * scale,
                py[j] * scale,
                (px[i + 1] - px[i]) * scale,
                (py[j + 1] - py[j]) * scale,
                tex[i],
                tex[j],
                tex[i + 1],
                tex[j + 1],
                shader
            );
        }
    }
}

// y is the middle of the line. align is 0 for the left, 0.5 for the center and 1 for the right
static void
Set_Text(const char *text, float x, float y, float pixels, float align, const vec4_t color, qboolean title = qfalse)
{
    fontheader_t *font = re.LoadFont(title ? "ovl-titulo" : "ovl-texto");
    const float   size = pixels / (title ? 14.5f : 10.5f);
    vec2_t        virtualScale;

    if (!font) {
        return;
    }

    x -= UI_FontStringWidth(font, text, -1) * size * align;
    virtualScale[0] = virtualScale[1] = size * Set_Scale();
    re.SetColor(color);
    re.DrawString(font, text, x / size, y / size - (title ? 19.0f : 14.0f) * 0.5f, -1, virtualScale);
}

static cvar_t *Set_Cvar(int setting)
{
    if (setting == SETTING_FOV) {
        return Cvar_Get("cg_fov", "80", CVAR_ARCHIVE);
    }

    return Cvar_Get(crosshairSettings[setting].name, crosshairSettings[setting].value, CVAR_ARCHIVE);
}

static void Set_Range(int setting, int& min, int& max)
{
    min = setting == SETTING_FOV ? VIEW_FOV_MIN : crosshairSettings[setting].min;
    max = setting == SETTING_FOV ? VIEW_FOV_MAX : crosshairSettings[setting].max;
}

static int Set_Get(int setting)
{
    int min, max;

    Set_Range(setting, min, max);
    return Q_clamp_int((int)(Set_Cvar(setting)->value + 0.5f), min, max);
}

static void Set_Put(int setting, int value)
{
    int min, max;

    Set_Range(setting, min, max);
    value = Q_clamp_int(value, min, max);
    if (value != Set_Cvar(setting)->value) {
        Cvar_Set(Set_Cvar(setting)->name, va("%i", value));
    }
}

static int Set_ActiveTextures(void)
{
    return Q_clamp_int(Cvar_VariableIntegerValue("r_hdTextures"), 0, ARRAY_LEN(textureNames) - 1);
}

// The image of the game has no options, and the dot has no lines
static qboolean Set_Usable(const control_t *control)
{
    const int style = Set_Get(CROSSHAIR_STYLE);

    switch (control->setting) {
    case CROSSHAIR_COLOR:
    case CROSSHAIR_THICKNESS:
    case CROSSHAIR_ALPHA:
    case CROSSHAIR_OUTLINE:
        return (qboolean)(style != CROSSHAIR_ORIGINAL);
    case CROSSHAIR_LENGTH:
    case CROSSHAIR_GAP:
    case CROSSHAIR_CENTER:
        return (qboolean)(style == CROSSHAIR_CROSS || style == CROSSHAIR_T);
    default:
        return qtrue;
    }
}

// Area that reacts to the mouse, in units
static UIRect2D Set_Area(const control_t *control)
{
    const float y = SET_Y + control->y;

    switch (control->type) {
    case CONTROL_APPLY:
        return UIRect2D(SET_VALUE_X, y - 17.0f, SET_VALUE_W - 3.0f, 34.0f);
    case CONTROL_RESET:
        return UIRect2D(SET_X + SET_PADDING, y - 17.0f, 236.0f, 34.0f);
    case CONTROL_CLOSE:
        return UIRect2D(SET_X + SET_WIDTH - SET_PADDING - 236.0f, y - 17.0f, 236.0f, 34.0f);
    case CONTROL_CHECK:
        return UIRect2D(SET_X + SET_PADDING, y - 17.0f, SET_WIDTH - 2.0f * SET_PADDING, 34.0f);
    default:
        return UIRect2D(SET_VALUE_X - 6.0f, y - 17.0f, SET_VALUE_W + 12.0f, 34.0f);
    }
}

#define SLIDER_WIDTH (SET_VALUE_W - 62.0f) // the number goes at the right

CLASS_DECLARATION(UIWidget, UISettingsPanel, NULL) {
    {&W_LeftMouseDown,    &UISettingsPanel::Pressed },
    {&W_LeftMouseDragged, &UISettingsPanel::Dragged },
    {&W_LeftMouseUp,      &UISettingsPanel::Released},
    {NULL,                NULL                      }
};

UISettingsPanel::UISettingsPanel()
{
    setBackgroundColor(UClear, true);
    setBorderStyle(border_none);
    AllowActivate(true);
    m_held     = -1;
    m_textures = 0;
}

void UISettingsPanel::Opened(void)
{
    m_held     = -1;
    m_textures = Set_ActiveTextures();
}

int UISettingsPanel::ControlAt(float x, float y)
{
    const UIPoint2D pos(x / Set_Scale(), y / Set_Scale());

    for (size_t i = 0; i < ARRAY_LEN(controls); i++) {
        if (controls[i].type == CONTROL_APPLY && m_textures == Set_ActiveTextures()) {
            continue; // nothing to apply
        }
        if (Set_Area(&controls[i]).contains(pos) && Set_Usable(&controls[i])) {
            return i;
        }
    }

    return -1;
}

void UISettingsPanel::MoveSlider(float x)
{
    const control_t *control = &controls[m_held];
    int              min, max;

    Set_Range(control->setting, min, max);
    x = Q_clamp_float((x / Set_Scale() - SET_VALUE_X) / SLIDER_WIDTH, 0.0f, 1.0f);
    Set_Put(control->setting, (int)(min + x * (max - min) + 0.5f));
}

void UISettingsPanel::Pressed(Event *ev)
{
    const float x      = ev->GetFloat(1);
    const float column = (x / Set_Scale() - SET_VALUE_X) / SET_VALUE_W;

    m_held = ControlAt(x, ev->GetFloat(2));
    if (m_held < 0) {
        return;
    }

    switch (controls[m_held].type) {
    case CONTROL_STYLE:
        Set_Put(CROSSHAIR_STYLE, (int)(column * CROSSHAIR_NUM_STYLES));
        break;
    case CONTROL_COLOR:
        Set_Put(CROSSHAIR_COLOR, (int)(column * ARRAY_LEN(crosshairColors)));
        break;
    case CONTROL_SLIDER:
        MoveSlider(x);
        break;
    case CONTROL_CHECK:
        Set_Put(controls[m_held].setting, !Set_Get(controls[m_held].setting));
        break;
    case CONTROL_TEXTURES:
        m_textures = Q_clamp_int((int)(column * ARRAY_LEN(textureNames)), 0, ARRAY_LEN(textureNames) - 1);
        break;
    default:
        break;
    }
}

void UISettingsPanel::Dragged(Event *ev)
{
    if (m_held >= 0 && controls[m_held].type == CONTROL_SLIDER) {
        MoveSlider(ev->GetFloat(1));
    }
}

// The buttons act when the mouse is released over them
void UISettingsPanel::Released(Event *ev)
{
    const int held = m_held;

    m_held = -1;
    if (held < 0 || ControlAt(ev->GetFloat(1), ev->GetFloat(2)) != held) {
        return;
    }

    if (controls[held].type == CONTROL_RESET) {
        for (int i = 0; i < CROSSHAIR_NUM_SETTINGS; i++) {
            Set_Put(i, atoi(crosshairSettings[i].value));
        }
        Set_Put(SETTING_FOV, VIEW_FOV_MIN);
    } else if (controls[held].type == CONTROL_APPLY) {
        Cbuf_AddText(va("popmenu 0\nset r_hdTextures %i\nvid_restart\n", m_textures));
    } else if (controls[held].type == CONTROL_CLOSE) {
        Cbuf_AddText("popmenu 0\n");
    }
}

// Real size, over a dark and a light background
void UISettingsPanel::DrawPreview(void)
{
    static const vec4_t dark  = {0.13f, 0.15f, 0.12f, 1.0f};
    static const vec4_t light = {0.62f, 0.62f, 0.56f, 1.0f};
    const float         x     = SET_X + SET_PADDING;
    const float         y     = SET_Y + 116.0f;
    const float         half  = (SET_WIDTH - 2.0f * SET_PADDING) * 0.5f;
    const float         h     = 140.0f;
    int                 values[CROSSHAIR_NUM_SETTINGS];

    Set_Box(x, y, half, h, dark);
    Set_Box(x + half, y, half, h, light);

    for (int i = 0; i < CROSSHAIR_NUM_SETTINGS; i++) {
        values[i] = Set_Get(i);
    }
    for (int i = 0; i < 2; i++) {
        SCR_DrawCrosshairShape(
            values, (int)((x + half * (i + 0.5f)) * Set_Scale()), (int)((y + h * 0.5f) * Set_Scale())
        );
    }
}

void UISettingsPanel::Draw(void)
{
    const int hover = m_held >= 0 ? m_held : ControlAt(uid.mouseX, uid.mouseY);

    Set_Frame(SET_ART "panel", SET_X, SET_Y, SET_WIDTH, SET_HEIGHT, 18.0f, setPanel);
    Set_Text("Ajustes", SET_X + SET_PADDING, SET_Y + 38.0f, 32.0f, 0.0f, setCream, qtrue);
    Set_Text("Se aplican al instante", SET_X + SET_WIDTH - SET_PADDING, SET_Y + 40.0f, 18.0f, 1.0f, setGray);
    Set_Box(SET_X + SET_PADDING, SET_Y + 66.0f, SET_WIDTH - 2.0f * SET_PADDING, 1.0f, setLine);
    Set_Text("Mira", SET_X + SET_PADDING, SET_Y + 92.0f, 23.0f, 0.0f, setCream, qtrue);
    DrawPreview();
    Set_Box(SET_X + SET_PADDING, SET_Y + 606.0f, SET_WIDTH - 2.0f * SET_PADDING, 1.0f, setLine);
    Set_Text("Vista", SET_X + SET_PADDING, SET_Y + 630.0f, 23.0f, 0.0f, setCream, qtrue);

    for (size_t i = 0; i < ARRAY_LEN(controls); i++) {
        const control_t *control = &controls[i];
        const qboolean   usable  = Set_Usable(control);
        const qboolean   lit     = (qboolean)(hover == (int)i);
        const float     *color   = usable ? setWhite : setGray;
        const float      y       = SET_Y + control->y;
        const int        value   = control->setting >= 0 ? Set_Get(control->setting) : 0;

        if (control->type == CONTROL_APPLY && m_textures == Set_ActiveTextures()) {
            Set_Text("La primera vez demora un poco en cada mapa", SET_X + SET_WIDTH - SET_PADDING, y, 17.0f, 1.0f, setGray);
            continue;
        }

        if (control->type == CONTROL_RESET || control->type == CONTROL_APPLY || control->type == CONTROL_CLOSE) {
            const UIRect2D area = Set_Area(control);

            Set_Frame(
                SET_ART "relleno", area.pos.x, area.pos.y, area.size.width, area.size.height, 10.0f, lit ? setHover : setButton
            );
            Set_Text(control->label, area.pos.x + area.size.width * 0.5f, y, 20.0f, 0.5f, control->type == CONTROL_APPLY ? setGold : setWhite);
            continue;
        }

        Set_Text(control->label, SET_X + SET_PADDING, y, 20.0f, 0.0f, color);

        if (control->type == CONTROL_STYLE) {
            const float w = SET_VALUE_W / CROSSHAIR_NUM_STYLES;

            for (int j = 0; j < CROSSHAIR_NUM_STYLES; j++) {
                Set_Box(SET_VALUE_X + w * j, y - 15.0f, w - 3.0f, 30.0f, value == j ? setGold : lit ? setHover : setButton);
                Set_Text(styleNames[j], SET_VALUE_X + w * (j + 0.5f) - 1.5f, y, 17.0f, 0.5f, value == j ? setBlack : setWhite);
            }
        } else if (control->type == CONTROL_TEXTURES) {
            const float w = SET_VALUE_W / ARRAY_LEN(textureNames);

            for (size_t j = 0; j < ARRAY_LEN(textureNames); j++) {
                const qboolean chosen = (qboolean)(m_textures == (int)j);

                Set_Box(SET_VALUE_X + w * j, y - 15.0f, w - 3.0f, 30.0f, chosen ? setGold : lit ? setHover : setButton);
                Set_Text(textureNames[j], SET_VALUE_X + w * (j + 0.5f) - 1.5f, y, 17.0f, 0.5f, chosen ? setBlack : setWhite);
            }
        } else if (control->type == CONTROL_COLOR) {
            const float w = SET_VALUE_W / ARRAY_LEN(crosshairColors);

            for (size_t j = 0; j < ARRAY_LEN(crosshairColors); j++) {
                const vec4_t swatch = {
                    crosshairColors[j][0], crosshairColors[j][1], crosshairColors[j][2], usable ? 1.0f : 0.25f
                };

                if (usable && value == (int)j) {
                    Set_Box(SET_VALUE_X + w * j, y - 15.0f, w - 4.0f, 30.0f, setGold);
                } else {
                    Set_Box(SET_VALUE_X + w * j + 2.0f, y - 13.0f, w - 8.0f, 26.0f, setTrack);
                }
                Set_Box(SET_VALUE_X + w * j + 3.0f, y - 12.0f, w - 10.0f, 24.0f, swatch);
            }
        } else if (control->type == CONTROL_SLIDER) {
            int   min, max;
            float filled;

            Set_Range(control->setting, min, max);
            filled = SLIDER_WIDTH * (value - min) / (max - min);
            Set_Box(SET_VALUE_X, y - 2.5f, SLIDER_WIDTH, 5.0f, setTrack);
            if (usable) {
                Set_Box(SET_VALUE_X, y - 2.5f, filled, 5.0f, setGold);
            }
            Set_Box(SET_VALUE_X + filled - 5.0f, y - 10.0f, 10.0f, 20.0f, !usable ? setTrack : lit ? setWhite : setCream);
            Set_Text(
                va(control->setting == CROSSHAIR_ALPHA ? "%i%%" : "%i", value), SET_VALUE_X + SET_VALUE_W, y, 20.0f, 1.0f, color
            );
        } else if (control->type == CONTROL_CHECK) {
            Set_Box(SET_VALUE_X, y - 11.0f, 22.0f, 22.0f, lit ? setGray : setTrack);
            Set_Box(SET_VALUE_X + 2.0f, y - 9.0f, 18.0f, 18.0f, setButton);
            if (value && usable) {
                Set_Box(SET_VALUE_X + 5.0f, y - 6.0f, 12.0f, 12.0f, setGold);
            }
        }
    }

    re.SetColor(NULL);
}

CLASS_DECLARATION(UIButton, UISettingsButton, NULL) {
    {NULL, NULL}
};

void UISettingsButton::DrawUnpressed(void)
{
    const float scale = Set_Scale();
    const float w     = m_frame.size.width / scale;
    const float h     = m_frame.size.height / scale;

    Set_Frame(SET_ART "panel", 0.0f, 0.0f, w, h, 12.0f, setPanel);
    Set_Text("Mira, vista y texturas", w * 0.5f, h * 0.5f, 22.0f, 0.5f, m_hovermaterial_active ? setGold : setCream);
}

void UISettingsButton::DrawPressed(void)
{
    DrawUnpressed();
}

void SCR_DrawCrosshairShape(const int *values, int centerX, int centerY)
{
    crosshairRect_t rects[CROSSHAIR_MAX_RECTS];
    const int       count = Crosshair_Build(values, centerX, centerY, uid.vidHeight, rects);
    const float    *rgb   = crosshairColors[Crosshair_Clamp(CROSSHAIR_COLOR, values[CROSSHAIR_COLOR])];
    const float     alpha = Crosshair_Clamp(CROSSHAIR_ALPHA, values[CROSSHAIR_ALPHA]) / 100.0f;
    const vec4_t    color = {rgb[0], rgb[1], rgb[2], alpha};
    const vec4_t    edge  = {0.0f, 0.0f, 0.0f, alpha};

    if (values[CROSSHAIR_STYLE] == CROSSHAIR_ORIGINAL) {
        const qhandle_t shader =
            re.RegisterShaderNoMip(Cvar_Get("cg_crosshair", "textures/hud/crosshair", CVAR_ARCHIVE)->string);

        if (shader) {
            const float w = re.GetShaderWidth(shader) * uid.scaleRes[0];
            const float h = re.GetShaderHeight(shader) * uid.scaleRes[1];

            re.SetColor(NULL);
            re.DrawStretchPic(centerX - w * 0.5f, centerY - h * 0.5f, w, h, 0, 0, 1, 1, shader);
        }
        return;
    }

    if (values[CROSSHAIR_OUTLINE]) {
        re.SetColor(edge);
        for (int i = 0; i < count; i++) {
            re.DrawBox(rects[i].x - 1, rects[i].y - 1, rects[i].w + 2, rects[i].h + 2);
        }
    }
    re.SetColor(color);
    for (int i = 0; i < count; i++) {
        re.DrawBox(rects[i].x, rects[i].y, rects[i].w, rects[i].h);
    }
}

void UI_PopMenu(qboolean restore_cvars); // cl_ui.cpp

#define SETTINGS_MENU "ovl_ajustes"

static UIWidgetContainer *settingsContainer;
static UISettingsPanel   *settingsPanel;

static void UI_Settings_f(void)
{
    Menu *current = menuManager.CurrentMenu();

    if (!settingsContainer) {
        return;
    }

    if (current && !str::cmp(current->m_name, SETTINGS_MENU)) {
        UI_PopMenu(qfalse);
        return;
    }

    // the panel uses the whole screen, whatever the current resolution is
    settingsContainer->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    settingsPanel->setFrame(UIRect2D(0, 0, uid.vidWidth, uid.vidHeight));
    settingsPanel->Opened();
    UI_PushMenu(SETTINGS_MENU);
}

// Before uWinMan.CreateMenus, which makes a menu of each container
void UI_CreateSettings(void)
{
    settingsContainer = new UIWidgetContainer;
    settingsContainer->setName(SETTINGS_MENU);
    settingsContainer->setAlwaysOnBottom(true);
    settingsContainer->InitFrame(NULL, 0, 0, uid.vidWidth, uid.vidHeight, 0);
    settingsContainer->setBackgroundColor(UClear, true);
    settingsContainer->setBorderStyle(border_none);

    settingsPanel = new UISettingsPanel;
    settingsPanel->InitFrame(settingsContainer, 0, 0, uid.vidWidth, uid.vidHeight, 0);

    for (UIWidget *widget = uWinMan.getFirstChild(); widget; widget = uWinMan.getNextChild(widget)) {
        if (!str::cmp(widget->getName(), "dm_main")) {
            UISettingsButton *button = new UISettingsButton;
            Event            *ev;

            button->InitFrame(widget, 0, 0, 128, 64, 0);
            ev = new Event(EV_Layout_VirtualRes);
            ev->AddInteger(1);
            button->ProcessEvent(ev);
            // below the image of the escape menu
            ev = new Event("rect");
            ev->AddFloat(216);
            ev->AddFloat(342);
            ev->AddFloat(208);
            ev->AddFloat(26);
            button->ProcessEvent(ev);
            button->LinkCommand("popmenu 0;wait 250;ajustes");
            break;
        }
    }

    Cmd_AddCommand("ajustes", UI_Settings_f);

    // F8 is free in the game, a key chosen by the player is respected
    const char *binding = Key_GetBinding(K_F8);
    if (Key_GetKey("ajustes") < 0 && (!binding || !*binding)) {
        Key_SetBinding(K_F8, "ajustes");
    }
}

void UI_ShutdownSettings(void)
{
    // the windows are deleted with the rest of the interface
    settingsContainer = NULL;
    settingsPanel     = NULL;
    Cmd_RemoveCommand("ajustes");
}
