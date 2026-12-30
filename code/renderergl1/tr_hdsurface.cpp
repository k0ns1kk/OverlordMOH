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
// The detail only exists where a pixel of the original texture covers more than one of the screen. Farther away
// the surface is exactly the one of the game, and nothing here applies to players or to the weapons they carry.

#include "tr_local.h"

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

float height(vec2 uv, float rate)
{
    return log(0.15 + dot(base(uv), vec3(0.27, 0.53, 0.20))) + (size.w > 0.0 ? 0.35 * size.w * grain(uv * size.xy, rate) : 0.0);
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
    float close = 1.0 - smoothstep(0.35, 1.0, rate);
    bool  own = mode.z > 0.5;

    if (close > 0.0 || own) {
        vec3  sx = dFdx(P), sy = dFdy(P);
        vec3  flat_ = normalize(cross(sx, sy));
        vec3  n = own ? normalize(N) : flat_;
        if (dot(n, P) > 0.0) {
            n = -n;
        }
        float h = height(uv, rate);
        vec2  dh = vec2(height(uv + dx, rate), height(uv + dy, rate)) - h;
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
            shade += 0.5 * size.w * close * grain(uv * size.xy, rate);
        }
        color.rgb *= clamp(shade, 0.55, 1.45);

        if (own) {
            // metal has little color, wood has a lot
            vec3  t = base(uv);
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
    GLint  modeAt, sizeAt, lightAt;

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

    // Only the images enlarged to 4K
    bool Enlarged(const image_t *image)
    {
        return image && image->internalFormat == GL_COMPRESSED_RGB_S3TC_DXT1_EXT && image->uploadWidth == image->width * 4;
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

void R_HD_InitSurfaces(void)
{
    program = 0;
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
    if (stage->bundle[second].numImageAnimations > 1 || !Enlarged(image)) {
        return qfalse;
    }

    const bool entity = !backEnd.currentStaticModel && backEnd.currentEntity && backEnd.currentEntity != &tr.worldEntity;
    const bool own    = entity && (backEnd.currentEntity->e.renderfx & RF_FIRST_PERSON);
    if (entity && !own && !Q_stricmpn(image->imgName, "textures/models/weapons/", 24)) {
        return qfalse; // the weapons of the others stay as they are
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

    qglUseProgram(program);
    qglUniform4f(modeAt, twoTextures, second, own, FogEnabled());
    qglUniform4f(sizeAt, image->width, image->height, r_hdRelief->value * (own ? 0.30f : 0.75f), own ? 0.0f : 0.40f);
    qglUniform3f(lightAt, light[0], light[1], light[2]);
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
