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

// Covers the main menu of the game
class UIMainPanel : public UIWidget
{
    int m_page;   // what is open beside the options
    int m_held;   // control under the button of the mouse, or -1
    int m_original; // the menu of the game is shown instead
    int m_mode;
    int m_map;
    int m_bots;

public:
    CLASS_PROTOTYPE(UIMainPanel);

protected:
    void Draw(void) override;
    int  BuildControls(void);
    int  ControlAt(float x, float y);
    void Pressed(Event *ev);
    void Released(Event *ev);
    void Activate(int control);
    void StartMatch(void);

public:
    UIMainPanel();
    void Opened(qboolean reset);
    void Resize(void);
    void ShowOriginal(void);
};

// Names to show. A map that is not of the game keeps the name of its file
const char *UI_MapName(const char *file);
const char *UI_ModeName(int gametype);

void UI_CreateMainMenu(void);
void UI_ShutdownMainMenu(void);
// reset is false when a menu opened from it is closed
void UI_MainMenuOpened(qboolean reset);
void UI_MainMenuResized(void);
// Once per frame, after the menu of the game was updated
void UI_MainMenuRefresh(void);
// Dims the match, or draws the scene when there is none
void UI_DrawMenuBackground(void);
// Whether it is also the menu of the matches
qboolean UI_ModernMenu(void);
