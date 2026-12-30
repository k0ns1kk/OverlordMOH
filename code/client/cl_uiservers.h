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

#define SERVERS_MENU "ovl_servidores"

typedef struct {
    char text[64];
} serverField_t;

class UIServersPanel : public UIWidget
{
    int           m_held;  // control under the button of the mouse, or -1
    int           m_focus; // field that gets the text
    int           m_top;   // first row in view
    int           m_clickTime;
    int           m_bar;   // the bar of the list is being moved
    char          m_selected[32];
    char          m_notice[96];
    serverField_t m_fields[3];

public:
    CLASS_PROTOTYPE(UIServersPanel);

protected:
    void     Draw(void) override;
    qboolean KeyEvent(int key, unsigned int time) override;
    void     CharEvent(int ch) override;
    void     BuildControls(void);
    void     BuildList(void);
    int      ControlAt(float x, float y);
    void     DrawRow(int row, qboolean lit);
    void     DrawEmpty(void);
    void     Pressed(Event *ev);
    void     Dragged(Event *ev);
    void     Released(Event *ev);
    void     Activate(int control);
    void     MoveBar(float y);
    void     ClickRow(int row, qboolean star);
    void     Select(int row);
    void     Connect(void);
    void     AddAddress(void);
    void     SetSource(int source);

public:
    UIServersPanel();
    void Opened(void);
};

void UI_CreateServers(void);
void UI_ShutdownServers(void);
