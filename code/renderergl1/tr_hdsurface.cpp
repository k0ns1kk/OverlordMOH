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

// tr_hdsurface.cpp: with the 4K textures, the surfaces get relief and fine grain up close, and the own weapon gets
// highlights on its metal and wood.
// The detail only exists up close, where a pixel of the original texture covers more than one of the screen. Farther away
// the surface is exactly the one of the game, and nothing here applies to players or to the weapons they carry.

#include "tr_local.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#define GLE(ret, name, ...) extern "C" name##proc *qgl##name;
QGL_2_0_PROCS;
#undef GLE

namespace
{
    const char *const vertexCode = R"(#version 120
attribute vec3 meshNormal;
varying vec3 P, N;
varying vec2 uv0, uv1;
void main()
{
    P = (gl_ModelViewMatrix * gl_Vertex).xyz;
    N = gl_NormalMatrix * meshNormal;
    uv0 = gl_MultiTexCoord0.xy;
    uv1 = gl_MultiTexCoord1.xy;
    gl_FrontColor = gl_Color;
    gl_BackColor = gl_Color;
    gl_FogFragCoord = -P.z;
    gl_Position = ftransform();
}
)";

    const char *const fragmentCode = R"(#version 120
uniform sampler2D tex0, tex1;
uniform vec4 mode;  // two textures, the first is the lightmap, own weapon, fog
uniform vec4 size;  // original size of the texture, strength of the relief, strength of the grain
uniform float kind; // 0 stone and wood, 1 ground, 2 leaves
uniform vec3 light; // direction in the space of the eye
varying vec3 P, N;
varying vec2 uv0, uv1;

float hash(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

float noise(vec2 p)
{
    vec2 i = floor(p), f = p - i;
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y) - 0.5;
}

vec3 base(vec2 uv)
{
    return mode.y > 0.5 ? texture2D(tex1, uv).rgb : texture2D(tex0, uv).rgb;
}

// Grain finer than the texture. Each size disappears before it can flicker.
float grain(vec2 p, float rate)
{
    float g = noise(p * 1.7) * (1.0 - smoothstep(0.15, 0.4, rate));
    g += 0.7 * noise(p * 3.9 + 17.0) * (1.0 - smoothstep(0.07, 0.18, rate));
    g += 0.5 * noise(p * 8.3 + 41.0) * (1.0 - smoothstep(0.03, 0.09, rate));
    return g;
}

// Thin strokes in two directions that bend a little
float blades(vec2 p, float rate)
{
    p += 1.6 * vec2(noise(p * 0.45), noise(p * 0.45 + 9.0));
    float a = noise(vec2(p.x * 0.87 + p.y * 0.50, p.y * 0.87 - p.x * 0.50) * vec2(4.2, 0.55));
    float b = noise(vec2(p.x * 0.64 - p.y * 0.77, p.y * 0.64 + p.x * 0.77) * vec2(3.6, 0.50) + 31.0);
    return 2.0 * max(a, b) * (1.0 - smoothstep(0.10, 0.28, rate)) - 0.3;
}

float fine(vec2 uv, vec3 t, float rate)
{
    vec2 p = uv * size.xy;
    if (kind > 0.5 && kind < 1.5 && t.g > 0.9 * t.r) {
        return blades(p, rate); // the green parts have grass, the rest is earth
    }
    return grain(p, rate);
}

vec3 soft(vec2 uv)
{
    float bias = kind > 1.5 ? 1.5 : 3.5; // wider would mix the color behind the transparent parts
    return mode.y > 0.5 ? texture2D(tex1, uv, bias).rgb : texture2D(tex0, uv, bias).rgb;
}

float light_(vec3 c)
{
    return dot(c, vec3(0.27, 0.53, 0.20));
}

void main()
{
    vec2 uv = mode.y > 0.5 ? uv1 : uv0;
    vec4 color = texture2D(tex0, uv0);
    if (mode.x > 0.5) {
        color *= texture2D(tex1, uv1);
    }
    color *= gl_Color;

    vec2  dx = dFdx(uv), dy = dFdy(uv);
    float rx = length(dx * size.xy), ry = length(dy * size.xy);
    float rate = max(max(rx, ry), 0.0001); // pixels of the original texture in one of the screen
    float close = (1.0 - smoothstep(0.35, 1.0, rate)) * (1.0 - smoothstep(300.0, 700.0, length(P))); // never far away
    bool  own = mode.z > 0.5;

    if (close > 0.0 || own) {
        vec3  sx = dFdx(P), sy = dFdy(P);
        vec3  flat_ = normalize(cross(sx, sy));
        vec3  n = own ? normalize(N) : flat_;
        if (dot(n, P) > 0.0) {
            n = -n;
        }
        // the drawing is taken as height, clear parts are higher
        vec3  t = base(uv);
        float here = light_(t), around = here, extra = 0.0, tiny = 0.0;
        vec2  dh = log(vec2(0.15) + vec2(light_(base(uv + dx)), light_(base(uv + dy)))) - log(0.15 + here);
        if (!own) {
            around = light_(soft(uv));
            tiny = fine(uv, t, rate);
            extra = 1.5 * log(0.15 + around) + 0.35 * size.w * tiny;
            dh += vec2(dFdx(extra), dFdy(extra));
        }
        vec3  r1 = cross(sy, n), r2 = cross(n, sx);
        float det = dot(sx, r1);
        float unit = length(sx) / max(rx, 0.0001); // size of a pixel of the texture in the world
        float amount = size.z * close;
        if (own) {
            // no relief where the drawing is stretched over the model
            vec2 a = dx * size.xy, b = dy * size.xy;
            amount = size.z * smoothstep(0.25, 0.6, 2.0 * abs(a.x * b.y - a.y * b.x) / max(dot(a, a) + dot(b, b), 0.0001));
        }
        vec3  bent = normalize(abs(det) * n - amount * unit * sign(det) * (dh.x * r1 + dh.y * r2));

        float shade = 1.0 + 0.9 * (dot(bent, light) - dot(n, light));
        if (!own) {
            shade += 0.5 * size.w * close * tiny;
            shade += 0.35 * close * clamp((here - around) / (around + 0.08), -0.5, 0.5); // deeper hollows
        }
        color.rgb *= clamp(shade, 0.55, 1.45);

        if (own) {
            // metal has little color, wood has a lot
            float top = max(t.r, max(t.g, t.b)), low = min(t.r, min(t.g, t.b));
            float metal = 1.0 - smoothstep(0.22, 0.42, (top - low) / max(top, 0.02));
            vec3  v = normalize(-P);
            float edge = pow(1.0 - max(dot(bent, v), 0.0), 3.0);
            float gloss = pow(max(dot(bent, normalize(v + light)), 0.0), mix(14.0, 38.0, metal));
            float sky = smoothstep(-0.1, 0.9, reflect(-v, bent).y); // reflected from above
            float worn = 0.45 + 1.1 * dot(t, vec3(0.3, 0.6, 0.1));  // the clear parts of the drawing shine more
            vec3  shine = gloss * mix(vec3(0.42, 0.36, 0.28), vec3(0.95, 0.98, 1.05), metal)
                       + edge * sky * mix(vec3(0.22, 0.20, 0.17), vec3(0.50, 0.53, 0.58), metal);
            color.rgb *= 0.78 + 0.34 * max(bent.y, 0.0) + 0.10 * max(-bent.x, 0.0); // rounder shape
            color.rgb += shine * worn * gl_Color.rgb;
        }
    }
    if (mode.w > 0.5) {
        color.rgb = mix(gl_Fog.color.rgb, color.rgb, clamp((gl_Fog.end - gl_FogFragCoord) * gl_Fog.scale, 0.0, 1.0));
    }
    gl_FragColor = color;
}
)";

    const GLuint NORMAL = 6;

    GLuint program;
    bool   resetKinds = true;
    float  sent[12]; // values that the program has
    std::unordered_map<GLuint, float> roughness;
    GLint  modeAt, sizeAt, kindAt, lightAt;

    GLuint Compile(GLenum type, const char *code)
    {
        const GLuint shader = qglCreateShader(type);
        GLint        ok     = 0;

        qglShaderSource(shader, 1, &code, NULL);
        qglCompileShader(shader);
        qglGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[1024] = "";
            qglGetShaderInfoLog(shader, sizeof(log), NULL, log);
            ri.Printf(PRINT_WARNING, "HD surfaces: %s\n", log);
        }
        return shader;
    }

    // The state after GL_State, see tr_backend.c
    bool FogEnabled()
    {
        return (glState.externalSetState & GLS_FOG) && (glState.glStateBits & GLS_FOG_ENABLED);
    }

    enum { KIND_NONE = -1, KIND_SOLID, KIND_GROUND, KIND_LEAVES };

    int FindKind(const char *name)
    {
        static const char *const skip[]   = {"mohmenu", "hud", "effects", "sky", "decals", "sprites", "common/", "env", "ovl", "misc_outside/treeline", "models/human", "models/gear", "models/flags"};
        static const char *const leaves[] = {"hedge", "bush", "leaf", "leaves", "ivy", "vine", "branch", "foliage", "shrub"};
        static const char *const ground[] = {"grass", "grs", "dirt", "mud", "ground", "road", "field"};

        if (Q_stricmpn(name, "textures/", 9)) {
            return KIND_NONE;
        }
        for (const char *s : skip) {
            if (!Q_stricmpn(name + 9, s, (int)strlen(s))) {
                return KIND_NONE;
            }
        }
        for (const char *s : leaves) {
            if (Q_stristr(name, s)) {
                return KIND_LEAVES;
            }
        }
        for (const char *s : ground) {
            if (Q_stristr(name, s)) {
                return KIND_GROUND;
            }
        }
        return KIND_SOLID;
    }

    // Beyond this distance the program changes nothing
    bool Far()
    {
        vec3_t low, high;

        VectorCopy(tess.xyz[0], low);
        VectorCopy(tess.xyz[0], high);
        for (int i = 1; i < tess.numVertexes; i++) {
            for (int j = 0; j < 3; j++) {
                low[j]  = std::min(low[j], tess.xyz[i][j]);
                high[j] = std::max(high[j], tess.xyz[i][j]);
            }
        }
        float distance = 0;
        for (int j = 0; j < 3; j++) {
            const float eye = backEnd.ori.viewOrigin[j], d = std::max({low[j] - eye, eye - high[j], 0.0f});
            distance += d * d;
        }
        return distance > 700.0f * 700.0f;
    }

    // Asked for every surface: remembers the answer of each image
    int Kind(const image_t *image, float& grain, float& rough)
    {
        static struct { GLuint texture; int kind; float grain, rough; } seen[1024];
        auto& entry = seen[image->texnum % 1024];

        if (resetKinds) {
            memset(seen, 0, sizeof(seen));
            resetKinds = false;
        }
        if (entry.texture != image->texnum) {
            entry.texture = image->texnum;
            entry.kind    = FindKind(image->imgName);
            const auto known = roughness.find(image->texnum);
            entry.rough      = known == roughness.end() ? 0.6f : known->second;
            entry.grain      = (entry.kind == KIND_SOLID ? 0.40f : entry.kind == KIND_GROUND ? 0.55f : 0.20f) * entry.rough;
        }
        grain = entry.grain;
        rough = entry.rough;
        return entry.kind;
    }
} // namespace

// 4K also smooths the edges and keeps the ground sharp at an angle, whatever the player had. Changes no setting.
int R_HD_Samples(int chosen)
{
    return r_hdTextures && r_hdTextures->integer >= 2 ? Q_max(chosen, 4) : chosen;
}

int R_HD_Anisotropy(int chosen)
{
    return r_hdTextures && r_hdTextures->integer >= 2 ? Q_max(chosen, 16) : chosen;
}

// Painted metal and smooth walls get almost no grain: it depends on how rough the drawing of the original is
void R_HD_SetRoughness(const image_t *image, const byte *pic, int w, int h)
{
    double change = 0, total = 0;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const byte *p = pic + (y * w + x) * 4, *right = pic + (y * w + (x + 1) % w) * 4, *down = pic + ((y + 1) % h * w + x) * 4;
            change += abs(p[1] - right[1]) + abs(p[1] - down[1]);
            total += p[1];
        }
    }
    const float value = (float)(change / (2.0 * total + 20.0 * w * h));
    roughness[image->texnum] = Com_Clamp(0.05f, 1.0f, (value - 0.03f) / 0.12f);
    ri.Printf(PRINT_DEVELOPER, "HDR %.3f %s\n", value, image->imgName);
}

void R_HD_InitSurfaces(void)
{
    program    = 0;
    resetKinds = true;
    roughness.clear();
    memset(sent, 0xff, sizeof(sent));
    if (r_hdTextures->integer < 2 || !r_hdRelief->integer || !qglCreateShader) {
        return;
    }

    const GLuint vertex = Compile(GL_VERTEX_SHADER, vertexCode), fragment = Compile(GL_FRAGMENT_SHADER, fragmentCode);
    GLint        ok     = 0;

    program = qglCreateProgram();
    qglAttachShader(program, vertex);
    qglAttachShader(program, fragment);
    qglBindAttribLocation(program, NORMAL, "meshNormal");
    qglLinkProgram(program);
    qglDeleteShader(vertex);
    qglDeleteShader(fragment);
    qglGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        R_HD_ShutdownSurfaces(); // the textures still work
        return;
    }
    qglUseProgram(program);
    qglUniform1i(qglGetUniformLocation(program, "tex0"), 0);
    qglUniform1i(qglGetUniformLocation(program, "tex1"), 1);
    modeAt  = qglGetUniformLocation(program, "mode");
    sizeAt  = qglGetUniformLocation(program, "size");
    kindAt  = qglGetUniformLocation(program, "kind");
    lightAt = qglGetUniformLocation(program, "light");
    qglUseProgram(0);
    ri.Printf(PRINT_ALL, "HD surfaces ready\n");
}

void R_HD_ShutdownSurfaces(void)
{
    if (program) {
        qglDeleteProgram(program);
    }
    program = 0;
}

qboolean RB_HD_Begin(const shaderStage_t *stage, qboolean twoTextures)
{
    if (!program || backEnd.in2D || r_lightmap->integer) {
        return qfalse;
    }
    if (twoTextures && stage->multitextureEnv != GL_MODULATE) {
        return qfalse;
    }

    const bool     second = twoTextures && stage->bundle[0].isLightmap;
    const image_t *image  = stage->bundle[second].image[0];
    if (stage->bundle[second].numImageAnimations > 1 || !image || image->width < 16 || image->height < 16) {
        return qfalse;
    }

    const bool entity = !backEnd.currentStaticModel && backEnd.currentEntity && backEnd.currentEntity != &tr.worldEntity;
    const bool own    = entity && (backEnd.currentEntity->e.renderfx & RF_FIRST_PERSON);
    float      grain, rough;
    const int  kind   = Kind(image, grain, rough);
    if (kind == KIND_NONE || (stage->stateBits & GLS_DSTBLEND_BITS) == GLS_DSTBLEND_ONE) {
        return qfalse;
    }
    if (entity && !own && !Q_stricmpn(image->imgName, "textures/models/", 16)) {
        return qfalse; // players, their weapons and everything that moves stay as they are, but not doors
    }

    if (!own && !backEnd.currentStaticModel && Far()) {
        return qfalse;
    }
    if (backEnd.currentStaticModel && DistanceSquared(backEnd.currentStaticModel->origin, backEnd.viewParms.ori.origin) > 1700.0f * 1700.0f) {
        return qfalse; // no model reaches 1000 units from its center
    }

    vec3_t light;
    if (own) {
        VectorSet(light, -0.38f, 0.68f, -0.63f); // above, to the left and ahead
    } else {
        const float *m = backEnd.viewParms.world.modelMatrix;
        const vec3_t w = {0.48f, 0.36f, 0.80f};
        for (int i = 0; i < 3; i++) {
            light[i] = m[i] * w[0] + m[4 + i] * w[1] + m[8 + i] * w[2];
        }
    }

    // Most calls repeat the values of the previous one
    const float relief = r_hdRelief->value * (own ? 0.30f : kind == KIND_LEAVES ? 0.20f : 0.25f + 0.50f * rough);
    const float now[12] = {(float)twoTextures, (float)second, (float)own, (float)FogEnabled(), (float)image->width, (float)image->height, relief, own ? 0.0f : grain, (float)kind, light[0], light[1], light[2]};
    qglUseProgram(program);
    if (memcmp(now, sent, sizeof(now))) {
        memcpy(sent, now, sizeof(now));
        qglUniform4f(modeAt, now[0], now[1], now[2], now[3]);
        qglUniform4f(sizeAt, now[4], now[5], now[6], now[7]);
        qglUniform1f(kindAt, now[8]);
        qglUniform3f(lightAt, now[9], now[10], now[11]);
    }
    if (own) {
        qglEnableVertexAttribArray(NORMAL);
        qglVertexAttribPointer(NORMAL, 3, GL_FLOAT, GL_FALSE, 16, tess.normal);
    }
    return qtrue;
}

void RB_HD_End(void)
{
    qglDisableVertexAttribArray(NORMAL);
    qglUseProgram(0);
}
