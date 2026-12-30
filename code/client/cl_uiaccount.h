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

// Panel of the account of Overlord
class UIAccountPanel : public UIWidget
{
    int m_held; // control under the button of the mouse, or -1

public:
    CLASS_PROTOTYPE(UIAccountPanel);

protected:
    void Draw(void) override;
    void Pressed(Event *ev);
    void Released(Event *ev);
    void Activate(int control);

public:
    UIAccountPanel();
};

void UI_CreateAccount(void);
void UI_ShutdownAccount(void);

// Own picture in a circle, or the first letter of the name. x and y are the center
void UI_DrawOwnPicture(float x, float y, float size);
