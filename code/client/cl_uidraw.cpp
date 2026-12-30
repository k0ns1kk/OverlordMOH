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
// Drawing of the own screens. A screen is always 941 units high, whatever its resolution is.

#include "cl_ui.h"
#include "cl_uidraw.h"

#define OVL_SCREEN 941.0f

float Ovl_Scale(void)
{
    return uid.vidHeight / OVL_SCREEN;
}

float Ovl_Width(void)
{
    return uid.vidWidth / Ovl_Scale();
}

void Ovl_Box(float x, float y, float w, float h, const vec4_t color)
{
    const float scale = Ovl_Scale();

    re.SetColor(color);
    re.DrawBox(x * scale, y * scale, Q_max(w * scale, 1.0f), Q_max(h * scale, 1.0f));
}

// Frame whose corners keep their size
void Ovl_Frame(const char *name, float x, float y, float w, float h, float corner, const vec4_t color)
{
    const float     scale  = Ovl_Scale();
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
void
Ovl_Text(const char *text, float x, float y, float pixels, float align, const vec4_t color, qboolean title)
{
    fontheader_t *font = re.LoadFont(title ? "ovl-titulo" : "ovl-texto");
    const float   size = pixels / (title ? 14.5f : 10.5f);
    vec2_t        virtualScale;

    if (!font) {
        return;
    }

    x -= UI_FontStringWidth(font, text, -1) * size * align;
    virtualScale[0] = virtualScale[1] = size * Ovl_Scale();
    re.SetColor(color);
    re.DrawString(font, text, x / size, y / size - (title ? 19.0f : 14.0f) * 0.5f, -1, virtualScale);
}

float Ovl_TextWidth(const char *text, float pixels, qboolean title)
{
    fontheader_t *font = re.LoadFont(title ? "ovl-titulo" : "ovl-texto");

    return font ? UI_FontStringWidth(font, text, -1) * pixels / (title ? 14.5f : 10.5f) : 0.0f;
}

float Ovl_TextWrap(const char *text, float x, float y, float pixels, float room, float step, const vec4_t color)
{
    char line[256];
    int  length = 0;

    line[0] = 0;
    while (*text) {
        const char *end = text;
        int         word;

        while (*end && *end != ' ') {
            end++;
        }
        word = Q_min((int)(end - text), (int)sizeof(line) - 2 - length);
        Com_Memcpy(line + length, text, word);
        line[length + word] = 0;

        if (length && Ovl_TextWidth(line, pixels) > room) {
            line[length] = 0;
            Ovl_Text(line, x, y, pixels, 0.0f, color);
            y += step;
            length = 0;
            continue;
        }

        length += word;
        line[length++] = ' ';
        line[length]   = 0;
        text           = *end ? end + 1 : end;
        if (length > (int)sizeof(line) - 3) {
            break;
        }
    }
    if (length) {
        Ovl_Text(line, x, y, pixels, 0.0f, color);
        y += step;
    }
    return y;
}

void Ovl_TextFit(const char *text, float x, float y, float pixels, float room, const vec4_t color)
{
    char shown[128];
    int  length;

    Q_strncpyz(shown, text, sizeof(shown) - 3);
    if (Ovl_TextWidth(shown, pixels) > room) {
        for (length = strlen(shown); length > 1; length--) {
            strcpy(shown + length - 1, "...");
            if (Ovl_TextWidth(shown, pixels) <= room) {
                break;
            }
        }
    }
    Ovl_Text(shown, x, y, pixels, 0.0f, color);
}

void Ovl_Pic(const char *name, float x, float y, float w, float h, const vec4_t color)
{
    const float     scale  = Ovl_Scale();
    const qhandle_t shader = re.RegisterShaderNoMip(name);

    if (shader) {
        re.SetColor(color);
        // Away from the edge, where the other side of the image is mixed in
        re.DrawStretchPic(x * scale, y * scale, w * scale, h * scale, 0.002f, 0.002f, 0.998f, 0.998f, shader);
    }
}

static int testX, testY;
static int testFrames = -1; // left with the button down, or -1 when the real mouse is used

static qboolean testHeld;

void Ovl_TestMouse_f(void)
{
    if (!Cvar_VariableIntegerValue("developer") || Cmd_Argc() < 3) {
        return;
    }

    testX      = (int)(atof(Cmd_Argv(1)) * Ovl_Scale());
    testY      = (int)(atof(Cmd_Argv(2)) * Ovl_Scale());
    // it stays down until the next one, to drag
    testHeld   = Cmd_Argc() > 3 && !Q_stricmp(Cmd_Argv(3), "abajo");
    testFrames = Cmd_Argc() > 3 && !testHeld ? 3 : 0;
}

void Ovl_TestMouse(void)
{
    if (testFrames < 0) {
        return;
    }

    uid.mouseX     = testX;
    uid.mouseY     = testY;
    // It arrives before the button goes down
    uid.mouseFlags = testHeld || testFrames == 1 || testFrames == 2;
    if (testFrames) {
        testFrames--;
    }
}

void Ovl_TestEscape_f(void)
{
    if (Cvar_VariableIntegerValue("developer")) {
        // or another key, by its number
        const int key = Cmd_Argc() > 1 ? atoi(Cmd_Argv(1)) : K_ESCAPE;

        CL_KeyEvent(key, qtrue, cls.realtime);
        CL_KeyEvent(key, qfalse, cls.realtime);
    }
}

void Ovl_TestType_f(void)
{
    if (Cvar_VariableIntegerValue("developer")) {
        for (const char *c = Cmd_Argv(1); *c; c++) {
            CL_CharEvent(*c);
        }
    }
}
