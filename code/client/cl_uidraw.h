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
#pragma once

#define OVL_ART "textures/ovl/marcador/"

float Ovl_Scale(void); // pixels of a unit
float Ovl_Width(void); // units of the screen width
void  Ovl_Box(float x, float y, float w, float h, const vec4_t color);
void  Ovl_Pic(const char *name, float x, float y, float w, float h, const vec4_t color);
// Frame whose corners keep their size
void  Ovl_Frame(const char *name, float x, float y, float w, float h, float corner, const vec4_t color);
// y is the middle of the line. align is 0 for the left, 0.5 for the center and 1 for the right
void  Ovl_Text(const char *text, float x, float y, float pixels, float align, const vec4_t color, qboolean title = qfalse);

// ovl_mouse x y [click]: moves the mouse of the menus in the automatic tests, only with "developer"
void Ovl_TestMouse_f(void);
// ovl_escape: presses the key, the same way
void Ovl_TestEscape_f(void);
// ovl_type text: writes it, in the same way
void Ovl_TestType_f(void);
void Ovl_TestMouse(void);

// Returns the middle of the line after the last one
float Ovl_TextWrap(const char *text, float x, float y, float pixels, float room, float step, const vec4_t color);
// Cuts the text that does not fit
void Ovl_TextFit(const char *text, float x, float y, float pixels, float room, const vec4_t color);

float Ovl_TextWidth(const char *text, float pixels, qboolean title = qfalse);
