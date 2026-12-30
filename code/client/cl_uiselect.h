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

// Cards to choose the team and the weapon
class UISelectPanel : public UIWidget
{
    int m_held; // card or button under the button of the mouse, or -1

public:
    CLASS_PROTOTYPE(UISelectPanel);

protected:
    void     Draw(void) override;
    qboolean KeyEvent(int key, unsigned int time) override;
    void     DrawTeams(int hover);
    void     DrawWeapons(int hover);
    void     DrawModel(const char *model, float x, float y, float size, vec3_t angles, float distance, const char *anim);
    int      ControlAt(float x, float y);
    void     Pressed(Event *ev);
    void     Released(Event *ev);
    void     Activate(int control);

public:
    UISelectPanel();
    void Opened(void);
};

void UI_CreateSelect(void);
void UI_ShutdownSelect(void);
// Opens the cards in place of the original menu. false when they are not for it
qboolean UI_OpenSelect(const char *menu);
