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
// Interface images and fonts that are part of the program itself.
// They live in their own folders and never replace a file of the game,
// so the pure server checks on the pk3 files stay as they were.

#include "q_shared.h"
#include "qcommon.h"
#include "ui_assets.h"
#include "zlib.h"

typedef struct {
    const char          *name;
    const unsigned char *data;
    unsigned int         packedSize;
    unsigned int         size;
} uiAsset_t;

#include "ui_assets_data.h"

static const uiAsset_t *UI_FindAsset(const char *name)
{
    size_t i;

    for (i = 0; i < ARRAY_LEN(uiAssets); i++) {
        if (!Q_stricmp(uiAssets[i].name, name)) {
            return &uiAssets[i];
        }
    }

    return NULL;
}

int UI_AssetSize(const char *name)
{
    const uiAsset_t *asset = UI_FindAsset(name);

    return asset ? (int)asset->size : -1;
}

qboolean UI_ReadAsset(const char *name, void *buffer)
{
    const uiAsset_t *asset = UI_FindAsset(name);
    z_stream         stream;
    int              result;

    if (!asset) {
        return qfalse;
    }

    memset(&stream, 0, sizeof(stream));
    stream.next_in   = (Bytef *)asset->data;
    stream.avail_in  = asset->packedSize;
    stream.next_out  = (Bytef *)buffer;
    stream.avail_out = asset->size;

    if (inflateInit(&stream) != Z_OK) {
        return qfalse;
    }

    result = inflate(&stream, Z_FINISH);
    inflateEnd(&stream);

    return (qboolean)(result == Z_STREAM_END && !stream.avail_out);
}
