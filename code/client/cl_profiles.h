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

#define PROFILE_NAME 28
#define PROFILE_MAX  7

// Named copies of the settings of the interface, the crosshair and the graphics.
// They are kept in one file, and only the settings of the list are read from it.
void        Profiles_Load(void);
int         Profiles_Count(void);
const char *Profiles_Name(int index);
// Setting of a profile, or "" if it does not have it
const char *Profiles_Value(int index, const char *cvar);
int         Profiles_Find(const char *name);
// Creates it, or replaces the one with the same name. false when there is no room or no name
qboolean Profiles_Save(const char *name);
void     Profiles_Delete(int index);
// These two return true when the graphics have to start again
qboolean Profiles_Apply(int index);
qboolean Profiles_ApplyDefaults(void);
// Everything is now as in the profile
qboolean Profiles_InUse(int index);
