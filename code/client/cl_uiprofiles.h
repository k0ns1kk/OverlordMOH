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

// Panel to save the settings with a name and to bring them back
class UIProfilesPanel : public UIWidget
{
    char m_name[28];
    char m_message[96];
    int  m_held;    // control under the button of the mouse, or -1
    int  m_confirm; // control that waits for a second click, or -1

public:
    CLASS_PROTOTYPE(UIProfilesPanel);

protected:
    void     Draw(void) override;
    qboolean KeyEvent(int key, unsigned int time) override;
    void     CharEvent(int ch) override;
    void     Pressed(Event *ev);
    void     Released(Event *ev);
    void     Save(void);
    void     Activate(int control);

public:
    UIProfilesPanel();
    void Opened(void);
};

void UI_CreateProfiles(void);
void UI_ShutdownProfiles(void);
