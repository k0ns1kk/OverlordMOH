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

// Editor of the HUD: its parts are dragged with the mouse over the game
class UIHudEditor : public UIWidget
{
    int   m_part;    // the chosen one
    int   m_held;    // control under the button of the mouse, or -1
    bool  m_moving;  // the part goes with the mouse
    float m_grab[2]; // place of the mouse inside of the part

public:
    CLASS_PROTOTYPE(UIHudEditor);

protected:
    void     Draw(void) override;
    qboolean KeyEvent(int key, unsigned int time) override;
    void     DrawPart(int part, qboolean lit);
    void     MoveSlider(float x);
    void     Pressed(Event *ev);
    void     Dragged(Event *ev);
    void     Released(Event *ev);

public:
    UIHudEditor();
    void Opened(void);
};

void UI_CreateHudEditor(void);
void UI_ShutdownHudEditor(void);
