/*
===========================================================================
Copyright (C) 2023-2024 the OpenMoHAA team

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

// tr_hdtexture.h: enlarges textures in the computer of the player, without OpenGL or files.
#pragma once

#include <cstdint>
#include <vector>

// Doubles an opaque texture that repeats at its edges. The new detail comes from the texture itself, and the
// average of each 2x2 block is the original pixel, so it looks the same from afar.
std::vector<uint8_t> HD_Double(const uint8_t *rgba, int width, int height);

// Compresses to BC1 (8 bytes for each 4x4 block) and appends it to out.
void HD_EncodeBC1(const uint8_t *rgba, int width, int height, std::vector<uint8_t>& out);

// Applies the brightness table of the game to the colors of the BC1 blocks.
void HD_ApplyTable(uint8_t *blocks, size_t size, const uint8_t table[256]);
