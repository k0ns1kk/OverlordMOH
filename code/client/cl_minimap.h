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

// Map of the place around the player, instead of the compass. It tells the same as the compass:
// the north, where the objective is and where the last shot came from. It never has players.
qboolean Minimap_Enabled(void);
cvar_t  *Minimap_Cvar(void);
// How much of the corner it takes, in pixels. 0 when it is somewhere else
void     Minimap_Corner(float *width, float *height);
// Before the 3D view
void Minimap_Prepare(void);
void Minimap_Draw(void);
