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
// The world seen from above, for the minimap. The image comes from the geometry of the map itself,
// so any map has one. Only what never moves is drawn: no players, doors, items nor vehicles.
// It is made again when the player leaves the area or changes to another floor.

#include "tr_local.h"

#ifndef GL_GENERATE_MIPMAP
#    define GL_GENERATE_MIPMAP 0x8191
#endif

#define MM_TEXTURE 1024
#define MM_AREA    5120.0f // side of the square that is kept
#define MM_LEAVE   1200.0f // from its middle
#define MM_FLOOR   40.0f   // change of height that makes another image
#define MM_CUT     80.0f   // what is higher than this over the floor does not cover the rooms
#define MM_SIDES   64

static struct {
    GLuint   texture;
    int      size; // pixels that are used
    qboolean ready;
    vec2_t   middle;
    float    floor;
} mm;

void R_ResetMinimap(void)
{
    mm.ready = qfalse;
}

// Before the textures of the renderer go away
void R_ShutdownMinimap(void)
{
    if (mm.texture) {
        qglDeleteTextures(1, &mm.texture);
    }
    Com_Memset(&mm, 0, sizeof(mm));
}

static void MM_BindTexture(void)
{
    GL_SelectTexture(0);
    if (!mm.texture) {
        qglGenTextures(1, &mm.texture);
        qglBindTexture(GL_TEXTURE_2D, mm.texture);
        qglTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, MM_TEXTURE, MM_TEXTURE, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
        qglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        // the smaller ones are made by the driver with each copy
        qglTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP, GL_TRUE);
        qglTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    } else {
        qglBindTexture(GL_TEXTURE_2D, mm.texture);
    }
    glState.currenttextures[0] = mm.texture;
}

// The picture of a surface without its light, so that the dark places can be read too
static image_t *MM_Image(const shader_t *shader)
{
    int i, j;

    if (!shader || shader->isSky || shader->isPortalSky || shader->polygonOffset
        || (shader->surfaceFlags & (SURF_SKY | SURF_NODRAW))) {
        return NULL;
    }

    for (i = 0; i < MAX_SHADER_STAGES && shader->unfoggedStages[i]; i++) {
        const shaderStage_t *stage = shader->unfoggedStages[i];

        if (!stage->active) {
            break;
        }
        if (!i && (stage->stateBits & (GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS)) && !(shader->contentFlags & CONTENTS_WATER)) {
            // glass, beams of light
            return NULL;
        }
        for (j = 0; j < NUM_TEXTURE_BUNDLES; j++) {
            const textureBundle_t *bundle = &stage->bundle[j];

            if (bundle->image[0] && !bundle->isLightmap && bundle->image[0] != tr.whiteImage
                && bundle->tcGen == TCGEN_TEXTURE) {
                return bundle->image[0];
            }
        }
    }
    return NULL;
}

typedef struct {
    float cut;
    float floor;
    float dim;
    qboolean walls; // only the line of the walls at the height of the cut
} mmPass_t;

static void MM_Vertex(const float *xyz, float s, float t)
{
    qglTexCoord2f(s, t);
    qglVertex3f(xyz[0], xyz[1], xyz[2]);
}

static void MM_WallLine(const float *a, const float *b, const float *c, float cut)
{
    const float *points[3];
    vec3_t       ends[3];
    int          count = 0;
    int          i;

    points[0] = a;
    points[1] = b;
    points[2] = c;
    for (i = 0; i < 3; i++) {
        const float *from = points[i];
        const float *to   = points[(i + 1) % 3];

        if ((from[2] > cut) != (to[2] > cut)) {
            const float frac = (cut - from[2]) / (to[2] - from[2]);

            ends[count][0] = from[0] + (to[0] - from[0]) * frac;
            ends[count][1] = from[1] + (to[1] - from[1]) * frac;
            count++;
        }
    }
    if (count == 2) {
        qglVertex3f(ends[0][0], ends[0][1], cut - 1.0f);
        qglVertex3f(ends[1][0], ends[1][1], cut - 1.0f);
    }
}

// Flat ground is plain, and the slopes show their relief
static void MM_Triangle(const float *a, const float *sa, const float *b, const float *sb, const float *c, const float *sc, const mmPass_t *pass)
{
    vec3_t ab, ac, normal;
    float  light;

    VectorSubtract(b, a, ab);
    VectorSubtract(c, a, ac);
    // the front of a triangle is clockwise
    CrossProduct(ac, ab, normal);
    if (VectorNormalize(normal) < 0.001f) {
        return;
    }

    if (pass->walls) {
        if (fabs(normal[2]) < 0.4f) {
            MM_WallLine(a, b, c, pass->cut);
        }
        return;
    }
    if (normal[2] < 0.05f) {
        return;
    }

    light = 0.74f * normal[2] - 0.35f * normal[0] + 0.35f * normal[1] + 0.12f;
    // the lower floors are darker
    light -= Com_Clamp(0.0f, 0.35f, (pass->floor - (a[2] + b[2] + c[2]) / 3.0f - 48.0f) / 700.0f);
    light = Com_Clamp(0.25f, 1.0f, light) * pass->dim;
    qglColor4f(light, light, light, 1.0f);
    MM_Vertex(a, sa[0], sa[1]);
    MM_Vertex(b, sb[0], sb[1]);
    MM_Vertex(c, sc[0], sc[1]);
}

static qboolean MM_Outside(const vec3_t mins, const vec3_t maxs, const mmPass_t *pass)
{
    const float half = MM_AREA * 0.5f;

    return (qboolean)(maxs[0] < mm.middle[0] - half || mins[0] > mm.middle[0] + half || maxs[1] < mm.middle[1] - half
                      || mins[1] > mm.middle[1] + half || mins[2] > pass->cut || (pass->walls && maxs[2] < pass->cut));
}

static void MM_DrawVerts(const drawVert_t *verts, const int *indexes, int count, const mmPass_t *pass)
{
    int i;

    for (i = 0; i + 2 < count; i += 3) {
        const drawVert_t *a = &verts[indexes[i]];
        const drawVert_t *b = &verts[indexes[i + 1]];
        const drawVert_t *c = &verts[indexes[i + 2]];

        MM_Triangle(a->xyz, a->st, b->xyz, b->st, c->xyz, c->st, pass);
    }
}

static void MM_Begin(image_t *image, const mmPass_t *pass)
{
    if (!pass->walls) {
        GL_Bind(image);
    }
    qglBegin(pass->walls ? GL_LINES : GL_TRIANGLES);
}

static void MM_DrawSurface(const msurface_t *surf, const mmPass_t *pass)
{
    image_t *image = MM_Image(surf->shader);
    vec3_t   mins, maxs;
    int      i, j;

    if (!image || !surf->data) {
        return;
    }

    switch (*surf->data) {
    case SF_FACE:
        {
            const srfSurfaceFace_t *face    = (const srfSurfaceFace_t *)surf->data;
            const int              *indexes = (const int *)((const byte *)face + face->ofsIndices);

            if (pass->walls ? fabs(face->plane.normal[2]) >= 0.4f : face->plane.normal[2] < 0.05f) {
                return;
            }
            ClearBounds(mins, maxs);
            for (i = 0; i < face->numPoints; i++) {
                AddPointToBounds(face->points[i], mins, maxs);
            }
            if (MM_Outside(mins, maxs, pass)) {
                return;
            }
            MM_Begin(image, pass);
            for (i = 0; i + 2 < face->numIndices; i += 3) {
                const float *a = face->points[indexes[i]];
                const float *b = face->points[indexes[i + 1]];
                const float *c = face->points[indexes[i + 2]];

                MM_Triangle(a, a + 3, b, b + 3, c, c + 3, pass);
            }
            qglEnd();
        }
        break;
    case SF_TRIANGLES:
        {
            const srfTriangles_t *tris = (const srfTriangles_t *)surf->data;

            if (MM_Outside(tris->bounds[0], tris->bounds[1], pass)) {
                return;
            }
            MM_Begin(image, pass);
            MM_DrawVerts(tris->verts, tris->indexes, tris->numIndexes, pass);
            qglEnd();
        }
        break;
    case SF_GRID:
        {
            const srfGridMesh_t *grid = (const srfGridMesh_t *)surf->data;

            if (MM_Outside(grid->meshBounds[0], grid->meshBounds[1], pass)) {
                return;
            }
            MM_Begin(image, pass);
            for (i = 0; i < grid->height - 1; i++) {
                for (j = 0; j < grid->width - 1; j++) {
                    const int corner     = i * grid->width + j;
                    const int indexes[6] = {
                        corner, corner + grid->width, corner + 1, corner + 1, corner + grid->width, corner + grid->width + 1
                    };

                    MM_DrawVerts(grid->verts, indexes, 6, pass);
                }
            }
            qglEnd();
        }
        break;
    default:
        break;
    }
}

static void MM_DrawTerrain(const cTerraPatchUnpacked_t *patch, const mmPass_t *pass)
{
    image_t *image = MM_Image(patch->shader);
    vec3_t   mins, maxs;
    int      i, j, k;

    VectorSet(mins, patch->x0, patch->y0, patch->z0);
    VectorSet(maxs, patch->x0 + 512.0f, patch->y0 + 512.0f, patch->z0 + 510.0f);
    if (!image || pass->walls || MM_Outside(mins, maxs, pass)) {
        return;
    }

    MM_Begin(image, pass);
    for (i = 0; i < 8; i++) {
        for (j = 0; j < 8; j++) {
            vec3_t xyz[4];
            vec2_t st[4];

            for (k = 0; k < 4; k++) {
                const int   col = j + (k & 1);
                const int   row = i + (k >> 1);
                const float u   = col / 8.0f;
                const float v   = row / 8.0f;
                int         axis;

                VectorSet(xyz[k], patch->x0 + col * 64.0f, patch->y0 + row * 64.0f, patch->z0 + patch->heightmap[row * 9 + col] * 2.0f);
                for (axis = 0; axis < 2; axis++) {
                    // the first index goes with x, the second with y
                    st[k][axis] = (1.0f - u) * ((1.0f - v) * patch->texCoord[0][0][axis] + v * patch->texCoord[0][1][axis])
                                + u * ((1.0f - v) * patch->texCoord[1][0][axis] + v * patch->texCoord[1][1][axis]);
                }
            }
            MM_Triangle(xyz[0], st[0], xyz[2], st[2], xyz[1], st[1], pass);
            MM_Triangle(xyz[1], st[1], xyz[2], st[2], xyz[3], st[3], pass);
        }
    }
    qglEnd();
}

static void MM_DrawPass(const mmPass_t *pass)
{
    const bmodel_t *world = &tr.world->bmodels[0];
    const float     half  = MM_AREA * 0.5f;
    int             i;

    Set2DWindow(
        0,
        0,
        mm.size,
        mm.size,
        mm.middle[0] - half,
        mm.middle[0] + half,
        mm.middle[1] - half,
        mm.middle[1] + half,
        -pass->cut,
        32768.0f
    );
    qglDisable(GL_BLEND);
    // the bits of the state do not know about the previous line
    GL_State(GLS_DEPTHMASK_TRUE | GLS_ATEST_GE_80);
    qglClear(GL_DEPTH_BUFFER_BIT);
    if (pass->walls) {
        GL_Bind(tr.whiteImage);
        qglLineWidth(Q_max(1.5f, mm.size / 400.0f));
        qglColor4f(0.80f, 0.77f, 0.68f, 1.0f);
    }

    for (i = 0; i < world->numSurfaces; i++) {
        MM_DrawSurface(world->firstSurface + i, pass);
    }
    for (i = 0; i < tr.world->numTerraPatches; i++) {
        MM_DrawTerrain(&tr.world->terraPatches[i], pass);
    }
}

// Uses the screen as a canvas, so it has to be called before the view of the player
void RE_PrepareMinimap(const vec3_t origin, float floor)
{
    mmPass_t pass;
    int      startTime;

    if (!tr.registered || !tr.world || r_norefresh->integer) {
        return;
    }
    if (mm.ready && fabs(origin[0] - mm.middle[0]) < MM_LEAVE && fabs(origin[1] - mm.middle[1]) < MM_LEAVE
        && fabs(floor - mm.floor) < MM_FLOOR) {
        return;
    }

    startTime = ri.Milliseconds();
    R_IssuePendingRenderCommands();
    mm.size      = Q_min(MM_TEXTURE, Q_min(glConfig.vidWidth, glConfig.vidHeight));
    mm.middle[0] = origin[0];
    mm.middle[1] = origin[1];
    mm.floor     = floor;
    mm.ready     = qtrue;

    Set2DWindow(0, 0, mm.size, mm.size, 0, 1, 0, 1, -1, 1);
    qglClearColor(0.055f, 0.06f, 0.065f, 1.0f);
    qglClear(GL_COLOR_BUFFER_BIT);

    // roofs and high ground, only to know what is there
    pass.cut   = 16384.0f;
    pass.floor = floor;
    pass.dim   = 0.33f;
    pass.walls = qfalse;
    MM_DrawPass(&pass);

    pass.cut = floor + MM_CUT;
    pass.dim = 1.0f;
    MM_DrawPass(&pass);

    pass.walls = qtrue;
    MM_DrawPass(&pass);
    qglLineWidth(1.0f);

    MM_BindTexture();
    qglCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, mm.size, mm.size);

    Set2DWindow(0, 0, glConfig.vidWidth, glConfig.vidHeight, 0, glConfig.vidWidth, glConfig.vidHeight, 0, -1, 1);
    ri.Printf(PRINT_DEVELOPER, "minimap: %i ms\n", ri.Milliseconds() - startTime);
}

// A circle with the player in the middle, looking up
void RE_DrawMinimap(float x, float y, float radius, const vec3_t origin, float yaw, float range)
{
    const float used  = (float)mm.size / MM_TEXTURE;
    const float angle = DEG2RAD(yaw);
    // world directions of the right and of the top of the circle
    const float right[2] = {sin(angle), -cos(angle)};
    const float top[2]   = {cos(angle), sin(angle)};
    int         layer, i;

    if (!mm.ready) {
        return;
    }

    R_IssuePendingRenderCommands();
    MM_BindTexture();
    // the pictures of the game are dark without their light: the second layer adds the same image
    for (layer = 0; layer < 2; layer++) {
        GL_State(GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_SRC_ALPHA | (layer ? GLS_DSTBLEND_ONE : GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA));
        qglEnable(GL_BLEND);
        qglColor4f(1.0f, 1.0f, 1.0f, (layer ? 0.75f : 0.94f) * r_2DAlpha);
        qglBegin(GL_TRIANGLE_FAN);
        for (i = -1; i <= MM_SIDES; i++) {
            const float turn = i * 2.0f * M_PI / MM_SIDES;
            const float px   = i < 0 ? 0.0f : sin(turn);
            const float py   = i < 0 ? 0.0f : cos(turn);
            const float wx   = origin[0] + (right[0] * px + top[0] * py) * range;
            const float wy   = origin[1] + (right[1] * px + top[1] * py) * range;

            qglTexCoord2f(
                ((wx - mm.middle[0]) / MM_AREA + 0.5f) * used, ((wy - mm.middle[1]) / MM_AREA + 0.5f) * used
            );
            qglVertex3f(x + px * radius, y - py * radius, 0.0f);
        }
        qglEnd();
    }
    GL_State(GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA);
}
