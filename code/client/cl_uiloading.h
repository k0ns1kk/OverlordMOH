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

// Followed since the map begins to load until it is ready
void Loading_Begin(const char *map);
void Loading_Step(const char *resource, float estimate);
void Loading_End(void);
// Not while the renderer forgets its shaders
qboolean Loading_CanDraw(void);

// What the team has to do in the objective mode, empty when it is not known
const char *UI_TeamObjective(qboolean allies);

// Covers the original loading and connection screens in multiplayer
// false when they are left as they are
qboolean UI_DrawLoading(qboolean loading);
