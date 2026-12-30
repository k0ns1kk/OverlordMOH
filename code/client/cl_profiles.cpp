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
// DESCRIPTION:
// Profiles of the interface, the crosshair and the graphics.
// The resolution is left out, as it depends on the screen and not on the taste of the player.

#include "client.h"
#include "cl_profiles.h"

#define PROFILES_FILE "perfiles.cfg"
#define PROFILE_VALUE 64

// The defaults are the same as where each one is used: the game module may not have started yet,
// and without them its settings would be missing. The renderer always starts first.
static const struct {
    const char *name;
    const char *value;
} profileCvars[] = {
    // crosshair and view
    {"cg_crosshairStyle", "0"},
    {"cg_crosshairColor", "0"},
    {"cg_crosshairLength", "7"},
    {"cg_crosshairThickness", "2"},
    {"cg_crosshairGap", "4"},
    {"cg_crosshairAlpha", "100"},
    {"cg_crosshairCenter", "0"},
    {"cg_crosshairOutline", "1"},
    {"cg_crosshair", "textures/hud/crosshair"},
    {"ui_crosshair", "1"},
    {"cg_fov", "80"},
    // interface
    {"ui_hud_health", "100 0 0 100 1"},
    {"ui_hud_ammo", "100 0 0 100 1"},
    {"ui_hud_compass", "100 0 0 100 1"},
    {"ui_hud_weapons", "100 0 0 100 1"},
    {"ui_hud_topbar", "100 0 0 100 1"},
    {"ui_hud_kills", "100 0 0 100 1"},
    {"ui_hud_chat", "100 0 0 100 1"},
    {"ui_hud_messages", "100 0 0 100 1"},
    {"ui_hud_score", "100 0 0 100 1"},
    {"ui_weaponsbar", "1"},
    {"ui_compass", "1"},
    {"ui_notices", "1"},
    {"ui_minimap", "1"},
    {"ui_modernMenu", "1"},
    {"cg_killfeed", "1"},
    {"cg_roundBar", "1"},
    {"cg_modernScoreboard", "1"},
    {"cg_scoreboardAlpha", "0.75"},
    {"cg_spectatorHud", "1"},
    // graphics
    {"r_hdTextures", NULL},
    {"r_picmip", NULL},
    {"r_textureDetails", NULL},
    {"r_textureMode", NULL},
    {"r_gamma", NULL},
    {"r_subdivisions", NULL},
    {"r_ext_max_anisotropy", NULL},
    {"r_ext_texture_filter_anisotropic", NULL},
    {"r_ext_multisample", NULL},
    {"cg_shadows", "0"},
    {"cg_marks_add", "0"},
};
#define NUM_PROFILE_CVARS ARRAY_LEN(profileCvars)

typedef struct {
    char name[PROFILE_NAME];
    char values[NUM_PROFILE_CVARS][PROFILE_VALUE]; // empty when the file does not have it
} profile_t;

static profile_t profiles[PROFILE_MAX];
static int       numProfiles;

static void Profiles_Clean(char *out, const char *in, int size)
{
    int length = 0;

    for (; *in && length < size - 1; in++) {
        const unsigned char c = *in;

        if (c >= 32 && c != 127 && c != '"' && c != '\\' && c != ';' && (length || c != ' ')) {
            out[length++] = c;
        }
    }
    while (length && out[length - 1] == ' ') {
        length--;
    }
    out[length] = 0;
}

static int Profiles_CvarIndex(const char *cvar)
{
    for (size_t i = 0; i < NUM_PROFILE_CVARS; i++) {
        if (!Q_stricmp(profileCvars[i].name, cvar)) {
            return i;
        }
    }
    return -1;
}

// What it will be after the graphics start again
static const char *Profiles_Current(const cvar_t *var)
{
    return var->latchedString ? var->latchedString : var->string;
}

static void Profiles_Write(void)
{
    const fileHandle_t file = FS_FOpenFileWrite(PROFILES_FILE);

    if (!file) {
        return;
    }
    for (int i = 0; i < numProfiles; i++) {
        FS_Printf(file, "perfil \"%s\"\n", profiles[i].name);
        for (size_t j = 0; j < NUM_PROFILE_CVARS; j++) {
            if (*profiles[i].values[j]) {
                FS_Printf(file, "%s \"%s\"\n", profileCvars[j].name, profiles[i].values[j]);
            }
        }
    }
    FS_FCloseFile(file);
}

void Profiles_Load(void)
{
    profile_t *profile = NULL;
    char      *buffer;
    char      *text;

    for (size_t i = 0; i < NUM_PROFILE_CVARS; i++) {
        if (profileCvars[i].value) {
            Cvar_Get(profileCvars[i].name, profileCvars[i].value, CVAR_ARCHIVE);
        }
    }

    numProfiles = 0;
    if (FS_ReadFile(PROFILES_FILE, (void **)&buffer) <= 0) {
        return;
    }

    text = buffer;
    while (text) {
        char  key[64];
        char *value;

        Q_strncpyz(key, COM_ParseExt(&text, qtrue), sizeof(key));
        if (!text) {
            break;
        }
        value = COM_ParseExt(&text, qfalse);

        if (!strcmp(key, "perfil")) {
            char name[PROFILE_NAME];

            Profiles_Clean(name, value, sizeof(name));
            profile = NULL;
            if (*name && numProfiles < PROFILE_MAX && Profiles_Find(name) < 0) {
                profile = &profiles[numProfiles++];
                Com_Memset(profile, 0, sizeof(*profile));
                Q_strncpyz(profile->name, name, sizeof(profile->name));
            }
        } else if (profile && Profiles_CvarIndex(key) >= 0) {
            Profiles_Clean(profile->values[Profiles_CvarIndex(key)], value, PROFILE_VALUE);
        }
        SkipRestOfLine(&text);
    }
    FS_FreeFile(buffer);
}

int Profiles_Count(void)
{
    return numProfiles;
}

const char *Profiles_Name(int index)
{
    return profiles[index].name;
}

const char *Profiles_Value(int index, const char *cvar)
{
    const int i = Profiles_CvarIndex(cvar);

    return i < 0 ? "" : profiles[index].values[i];
}

int Profiles_Find(const char *name)
{
    for (int i = 0; i < numProfiles; i++) {
        if (!Q_stricmp(profiles[i].name, name)) {
            return i;
        }
    }
    return -1;
}

qboolean Profiles_Save(const char *wanted)
{
    char       name[PROFILE_NAME];
    profile_t *profile;
    int        index;

    Profiles_Clean(name, wanted, sizeof(name));
    index = Profiles_Find(name);
    if (!*name || (index < 0 && numProfiles == PROFILE_MAX)) {
        return qfalse;
    }

    profile = &profiles[index < 0 ? numProfiles++ : index];
    Com_Memset(profile, 0, sizeof(*profile));
    Q_strncpyz(profile->name, name, sizeof(profile->name));
    for (size_t i = 0; i < NUM_PROFILE_CVARS; i++) {
        const cvar_t *var = Cvar_FindVar(profileCvars[i].name);

        if (var) {
            Profiles_Clean(profile->values[i], Profiles_Current(var), PROFILE_VALUE);
        }
    }
    Profiles_Write();
    return qtrue;
}

void Profiles_Delete(int index)
{
    numProfiles--;
    memmove(&profiles[index], &profiles[index + 1], sizeof(profiles[0]) * (numProfiles - index));
    Profiles_Write();
}

static qboolean Profiles_Put(cvar_t *var, const char *value)
{
    if (!strcmp(Profiles_Current(var), value)) {
        // it can still be waiting from before
        return (qboolean)(var->latchedString != NULL);
    }
    // Cvar_Set would change it without the restart that it needs
    Cvar_SetLatched(var->name, value);
    return (qboolean)(var->latchedString != NULL);
}

qboolean Profiles_Apply(int index)
{
    qboolean restart = qfalse;

    for (size_t i = 0; i < NUM_PROFILE_CVARS; i++) {
        const char *value = profiles[index].values[i];

        if (*value) {
            cvar_t *var = Cvar_FindVar(profileCvars[i].name);

            if (var) {
                restart |= Profiles_Put(var, value);
            }
        }
    }
    return restart;
}

qboolean Profiles_ApplyDefaults(void)
{
    qboolean restart = qfalse;

    for (size_t i = 0; i < NUM_PROFILE_CVARS; i++) {
        cvar_t *var = Cvar_FindVar(profileCvars[i].name);

        if (var && var->resetString) {
            restart |= Profiles_Put(var, var->resetString);
        }
    }
    return restart;
}

qboolean Profiles_InUse(int index)
{
    for (size_t i = 0; i < NUM_PROFILE_CVARS; i++) {
        const cvar_t *var = Cvar_FindVar(profileCvars[i].name);

        if (*profiles[index].values[i] && (!var || strcmp(Profiles_Current(var), profiles[index].values[i]))) {
            return qfalse;
        }
    }
    return qtrue;
}
