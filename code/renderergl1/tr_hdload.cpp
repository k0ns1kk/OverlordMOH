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

// tr_hdload.cpp: r_hdTextures (0 original, 1 HD, 2 4K). The first time, the game enlarges the textures that the
// player already has and keeps them in the texturas-hd folder; after that it only reads them.
// The result is the same in every computer, so tr_hdtable.h lists the only accepted ones. A texture that is not
// listed, or a file that was changed, is never used.

#include "tr_local.h"
#include "tr_hdtexture.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

extern "C" {
extern int gl_filter_min, gl_filter_max;
}

namespace
{
    struct Known {
        uint64_t source;    // pixels and size of the original
        uint64_t result[2]; // blocks in HD and in 4K
    };

    const Known known[] = {
#include "tr_hdtable.h"
        {UINT64_MAX, {0, 0}}
    };

    // First 8 bytes of the SHA-256
    uint64_t Hash(const uint8_t *data, size_t size, uint32_t extra = 0)
    {
        static const uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
            0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
            0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
            0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
            0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
            0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t   h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
        const auto rotate = [](uint32_t v, int n) { return v >> n | v << (32 - n); };
        const auto block  = [&](const uint8_t *p) {
            uint32_t w[64], s[8];
            for (int i = 0; i < 16; i++) {
                w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
            }
            for (int i = 16; i < 64; i++) {
                const uint32_t a = w[i - 15], b = w[i - 2];
                w[i] = w[i - 16] + (rotate(a, 7) ^ rotate(a, 18) ^ a >> 3) + w[i - 7] + (rotate(b, 17) ^ rotate(b, 19) ^ b >> 10);
            }
            std::copy(h, h + 8, s);
            for (int i = 0; i < 64; i++) {
                const uint32_t t1 = s[7] + (rotate(s[4], 6) ^ rotate(s[4], 11) ^ rotate(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + k[i] + w[i];
                const uint32_t t2 = (rotate(s[0], 2) ^ rotate(s[0], 13) ^ rotate(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
                std::copy_backward(s, s + 7, s + 8);
                s[4] += t1;
                s[0] = t1 + t2;
            }
            for (int i = 0; i < 8; i++) {
                h[i] += s[i];
            }
        };

        size_t i = 0;
        for (; i + 64 <= size; i += 64) {
            block(data + i);
        }
        std::vector<uint8_t> tail(data + i, data + size);
        const uint64_t       bits = (uint64_t)(size + 4) * 8;
        for (int n = 24; n >= 0; n -= 8) {
            tail.push_back((uint8_t)(extra >> n));
        }
        tail.push_back(0x80);
        while (tail.size() % 64 != 56) {
            tail.push_back(0);
        }
        for (int n = 56; n >= 0; n -= 8) {
            tail.push_back((uint8_t)(bits >> n));
        }
        for (i = 0; i < tail.size(); i += 64) {
            block(&tail[i]);
        }
        return (uint64_t)h[0] << 32 | h[1];
    }

    // Walls, floors, objects and weapons. Not the sky, effects, interface, decals or uniforms.
    bool Eligible(const char *name)
    {
        static const char *const skip[] = {"mohmenu", "hud", "effects", "sky", "decals", "sprites", "common", "env", "ovl"};
        static const char *const models[] = {"weapons/", "items/", "natural/", "furniture/", "crates/", "sandbags/", "bunker/", "maps/", "lights/"};

        if (Q_stricmpn(name, "textures/", 9)) {
            return false;
        }
        for (const char *s : skip) {
            if (!Q_stricmpn(name + 9, s, (int)strlen(s))) {
                return false;
            }
        }
        if (Q_stricmpn(name + 9, "models/", 7)) {
            return true;
        }
        for (const char *s : models) {
            if (!Q_stricmpn(name + 16, s, (int)strlen(s))) {
                return true;
            }
        }
        return false;
    }

    // Fences, leaves and glass stay as they are
    bool Suitable(const uint8_t *pic, int w, int h)
    {
        if (w < 32 || h < 32 || w > 1024 || h > 1024 || (w & (w - 1)) || (h & (h - 1))) {
            return false;
        }
        for (int i = 0; i < w * h; i++) {
            if (pic[i * 4 + 3] != 255) {
                return false;
            }
        }
        return true;
    }

    uint64_t SourceHash(const uint8_t *pic, int w, int h)
    {
        return Hash(pic, (size_t)w * h * 4, (uint32_t)w << 16 | h);
    }

    // Same as R_MipMap, so the far levels are the ones of the game
    void Shrink(std::vector<uint8_t>& p, int& w, int& h)
    {
        const int nw = std::max(1, w / 2), nh = std::max(1, h / 2), dx = w > 1, dy = h > 1;

        for (int y = 0; y < nh; y++) {
            for (int x = 0; x < nw; x++) {
                for (int c = 0; c < 4; c++) {
                    const uint8_t *a = &p[((size_t)(y << dy) * w + (x << dx)) * 4 + c], *b = a + (size_t)dy * w * 4;
                    p[((size_t)y * nw + x) * 4 + c] = (a[0] + a[dx * 4] + b[0] + b[dx * 4]) >> 2;
                }
            }
        }
        w = nw, h = nh;
        p.resize((size_t)w * h * 4);
    }

    // All the levels in BC1, from the largest to 1x1
    std::vector<uint8_t> Make(const uint8_t *pic, int w, int h, int factor)
    {
        std::vector<uint8_t> big = HD_Double(pic, w, h), out;

        if (factor == 4) {
            const std::vector<uint8_t> mid = std::move(big);
            big                            = HD_Double(mid.data(), w * 2, h * 2);
            HD_EncodeBC1(big.data(), w * 4, h * 4, out);
            HD_EncodeBC1(mid.data(), w * 2, h * 2, out);
        } else {
            HD_EncodeBC1(big.data(), w * 2, h * 2, out);
        }
        std::vector<uint8_t> small(pic, pic + (size_t)w * h * 4);
        for (;;) {
            HD_EncodeBC1(small.data(), w, h, out);
            if (w == 1 && h == 1) {
                return out;
            }
            Shrink(small, w, h);
        }
    }

    size_t LevelSize(int w, int h)
    {
        return (size_t)((w + 3) / 4) * ((h + 3) / 4) * 8;
    }

    size_t TotalSize(int w, int h)
    {
        size_t size = LevelSize(w, h);
        while (w > 1 || h > 1) {
            w = std::max(1, w / 2), h = std::max(1, h / 2);
            size += LevelSize(w, h);
        }
        return size;
    }

    // The name is the original's hash: no file of the player can take the place of another texture
    std::filesystem::path CacheFile(uint64_t source, int factor)
    {
        char name[32];
        Com_sprintf(name, sizeof(name), "%016llx.bin", (unsigned long long)source);
        return std::filesystem::u8path(ri.Cvar_Get("fs_homepath", "", 0)->string) / "texturas-hd" / (factor == 4 ? "4k" : "hd") / name;
    }

    bool Read(const std::filesystem::path& path, std::vector<uint8_t>& data, size_t size, uint64_t expected)
    {
        std::ifstream f(path, std::ios::binary);

        data.resize(size);
        return f.read((char *)data.data(), size) && f.peek() == std::ifstream::traits_type::eof() && Hash(data.data(), size) == expected;
    }

    void Write(const std::filesystem::path& path, const std::vector<uint8_t>& data)
    {
        std::error_code             ec;
        const std::filesystem::path temporary = path.string() + ".tmp";

        std::filesystem::create_directories(path.parent_path(), ec);
        bool ok = false;
        {
            std::ofstream f(temporary, std::ios::binary | std::ios::trunc);
            ok = f.write((const char *)data.data(), data.size()) && f.flush();
        }
        if (ok) {
            std::filesystem::rename(temporary, path, ec);
        }
        if (!ok || ec) {
            std::filesystem::remove(temporary, ec); // a full disk only means doing it again next time
        }
    }

    int made, loaded, refused;
} // namespace

void R_HD_Apply(image_t *image, const byte *pic, int w, int h, int wrapX, int wrapY)
{
    const int factor = r_hdTextures->integer >= 2 ? 4 : 2;

    if (factor == 4 && r_hdTextures->integer && !Q_stricmpn(image->imgName, "textures/", 9)) {
        R_HD_SetRoughness(image, pic, w, h);
    }
    if (!r_hdTextures->integer || !qglCompressedTexImage2D || !Eligible(image->imgName) || !Suitable(pic, w, h)
        || std::max(w, h) * factor > glConfig.maxTextureSize) {
        return;
    }

    const uint64_t source = SourceHash(pic, w, h);
    const Known   *entry  = std::lower_bound(std::begin(known), std::end(known), source, [](const Known& a, uint64_t b) { return a.source < b; });
    if (entry == std::end(known) || entry->source != source) {
        return;
    }

    const uint64_t       expected = entry->result[factor == 4];
    const auto           path     = CacheFile(source, factor);
    std::vector<uint8_t> data;
    if (Read(path, data, TotalSize(w * factor, h * factor), expected)) {
        loaded++;
    } else {
        data = Make(pic, w, h, factor);
        if (Hash(data.data(), data.size()) != expected) {
            refused++;
            return;
        }
        Write(path, data);
        made++;
    }
    if (tr.needsLightScale) {
        HD_ApplyTable(data.data(), data.size(), R_LightScaleTable());
    }

    GL_SelectTexture(0);
    GL_Bind(image);
    size_t offset = 0;
    int    lw = w * factor, lh = h * factor;
    for (int level = 0; offset < data.size(); level++) {
        const size_t size = LevelSize(lw, lh);
        qglCompressedTexImage2D(GL_TEXTURE_2D, level, GL_COMPRESSED_RGB_S3TC_DXT1_EXT, lw, lh, 0, (GLsizei)size, data.data() + offset);
        offset += size;
        lw = std::max(1, lw / 2);
        lh = std::max(1, lh / 2);
    }
    if (textureFilterAnisotropic) {
        qglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, (GLint)Com_Clamp(1, maxAnisotropy, R_HD_Anisotropy(r_ext_max_anisotropy->integer)));
    }
    qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, gl_filter_min);
    qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, gl_filter_max);
    qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapX);
    qglTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapY);
    qglBindTexture(GL_TEXTURE_2D, 0);
    glState.currenttextures[0] = -1;
    GL_CheckErrors();

    image->uploadWidth    = w * factor;
    image->uploadHeight   = h * factor;
    image->internalFormat = GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
    image->bytesUsed      = (int)data.size();
}

void R_HD_Report(void)
{
    if (made || loaded || refused) {
        ri.Printf(PRINT_ALL, "HD textures: %d made, %d read, %d refused\n", made, loaded, refused);
    }
    made = loaded = refused = 0;
}

#ifdef HD_MAKE_TABLE
// hd_table LIST FIRST STEP: prints a row of tr_hdtable.h for every STEP-th name of the list
void R_HD_Table_f(void)
{
    std::ifstream list(ri.Cmd_Argv(1));
    std::string   name;
    for (int i = 0; std::getline(list, name); i++) {
        byte *pic;
        int   w, h;
        if (i % atoi(ri.Cmd_Argv(3)) != atoi(ri.Cmd_Argv(2)) || !Eligible(name.c_str()) || !R_LoadRawImage(name.c_str(), &pic, &w, &h)) {
            continue;
        }
        if (Suitable(pic, w, h)) {
            const std::vector<uint8_t> hd = Make(pic, w, h, 2), k4 = Make(pic, w, h, 4);
            ri.Printf(PRINT_ALL, "HDROW {0x%016llx, {0x%016llx, 0x%016llx}},\n", (unsigned long long)SourceHash(pic, w, h),
                (unsigned long long)Hash(hd.data(), hd.size()), (unsigned long long)Hash(k4.data(), k4.size()));
        }
        R_FreeRawImage(pic);
    }
    ri.Printf(PRINT_ALL, "HDEND\n");
}
#endif
