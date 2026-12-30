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

class UISettingsPanel : public UIWidget
{
    int m_held;     // control under the button of the mouse, or -1
    int m_textures; // chosen, not applied yet

public:
    CLASS_PROTOTYPE(UISettingsPanel);

protected:
    void Draw(void) override;
    void DrawPreview(void);
    int  ControlAt(float x, float y);
    void MoveSlider(float x);
    void Pressed(Event *ev);
    void Dragged(Event *ev);
    void Released(Event *ev);

public:
    UISettingsPanel();
    void Opened(void);
};

// Opens the panel from the escape menu
class UISettingsButton : public UIButton
{
public:
    CLASS_PROTOTYPE(UISettingsButton);

private:
    void DrawPressed(void) override;
    void DrawUnpressed(void) override;
};

void SCR_DrawCrosshairShape(const int *values, int centerX, int centerY);
void UI_CreateSettings(void);
void UI_ShutdownSettings(void);
