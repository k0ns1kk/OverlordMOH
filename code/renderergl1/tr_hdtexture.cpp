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

// tr_hdtexture.cpp: enlarges textures with detail taken from the same image, and BC1 compression.
// It only uses single precision sums, subtractions and products: the result is the same in every computer.

#include "tr_hdtexture.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <thread>

namespace
{
    struct Plane {
        int                w, h;
        std::vector<float> v;

        Plane(int width, int height)
            : w(width)
            , h(height)
            , v((size_t)width * height)
        {}

        // w and h are powers of two
        float  at(int x, int y) const { return v[(size_t)(y & (h - 1)) * w + (x & (w - 1))]; }
        float *row(int y) { return &v[(size_t)(y & (h - 1)) * w]; }
    };

    void Parallel(int count, const std::function<void(int, int)>& work)
    {
        const int                threads = std::min<int>(std::max(1u, std::thread::hardware_concurrency()), std::max(1, count / 16));
        std::vector<std::thread> pool;

        for (int t = 1; t < threads; t++) {
            pool.emplace_back(work, count * t / threads, count * (t + 1) / threads);
        }
        work(0, count / threads);
        for (auto& t : pool) {
            t.join();
        }
    }

    // Separable filter: each output (x, y) mixes "taps" samples from base(x)
    Plane Filter(const Plane& in, int scale, const float *even, const float *odd, int taps, int first)
    {
        Plane mid(in.w * scale, in.h), out(in.w * scale, in.h * scale);

        Parallel(mid.h, [&](int a, int b) {
            for (int y = a; y < b; y++) {
                float *o = mid.row(y);
                for (int x = 0; x < mid.w; x++) {
                    const float *k    = (scale == 2 && !(x & 1)) ? even : odd;
                    const int    base = scale == 2 ? ((x + 1) >> 1) + first : x + first;
                    float        s    = 0;
                    for (int i = 0; i < taps; i++) {
                        s += k[i] * in.at(base + i, y);
                    }
                    o[x] = s;
                }
            }
        });
        Parallel(out.h, [&](int a, int b) {
            for (int y = a; y < b; y++) {
                const float *k    = (scale == 2 && !(y & 1)) ? even : odd;
                const int    base = scale == 2 ? ((y + 1) >> 1) + first : y + first;
                float       *o    = out.row(y);
                std::fill(o, o + out.w, 0.0f);
                for (int i = 0; i < taps; i++) {
                    const float *r = mid.row(base + i);
                    for (int x = 0; x < out.w; x++) {
                        o[x] += k[i] * r[x];
                    }
                }
            }
        });
        return out;
    }

    // Catmull-Rom at the phases 0.75 and 0.25
    Plane Up(const Plane& in)
    {
        static const float even[4] = {-0.0234375f, 0.2265625f, 0.8671875f, -0.0703125f};
        static const float odd[4]  = {-0.0703125f, 0.8671875f, 0.2265625f, -0.0234375f};
        return Filter(in, 2, even, odd, 4, -2);
    }

    // Gaussian with a sigma close to 0.9
    Plane Blur(const Plane& in)
    {
        static const float k[7] = {0.0017f, 0.0376f, 0.2392f, 0.443f, 0.2392f, 0.0376f, 0.0017f};
        return Filter(in, 1, k, k, 7, -3);
    }

    // Adds to each block the difference with its original pixel
    void Project(Plane& big, const Plane& in, bool smooth)
    {
        Plane diff(in.w, in.h);

        for (int y = 0; y < in.h; y++) {
            const float *a = big.row(y * 2), *b = big.row(y * 2 + 1), *s = &in.v[(size_t)y * in.w];
            float       *d = diff.row(y);
            for (int x = 0; x < in.w; x++) {
                d[x] = s[x] - (a[2 * x] + a[2 * x + 1] + b[2 * x] + b[2 * x + 1]) * 0.25f;
            }
        }
        if (smooth) {
            const Plane u = Up(diff);
            for (size_t i = 0; i < big.v.size(); i++) {
                big.v[i] += u.v[i];
            }
        } else {
            for (int y = 0; y < big.h; y++) {
                float       *a = big.row(y);
                const float *d = diff.row(y >> 1);
                for (int x = 0; x < big.w; x++) {
                    a[x] += d[x >> 1];
                }
            }
        }
    }

    // Rounds and keeps the sum of each factor x factor block inside 0..255
    void Quantize(const Plane& big, const uint8_t *src, int channel, int factor, uint8_t *dst)
    {
        const int w = big.w / factor, h = big.h / factor, n = factor * factor;

        Parallel(h, [&](int a, int b) {
            std::vector<int> px(n);
            for (int y = a; y < b; y++) {
                for (int x = 0; x < w; x++) {
                    int rest = src[((size_t)y * w + x) * 4 + channel] * n;
                    for (int i = 0; i < n; i++) {
                        const float f = big.v[(size_t)(y * factor + i / factor) * big.w + x * factor + i % factor];
                        px[i]         = std::min(255, std::max(0, (int)(f + 0.5f)));
                        rest -= px[i];
                    }
                    // Spreads what is missing one by one; it always ends because the average is inside 0..255
                    for (int i = 0; rest; i = (i + 1) % n) {
                        const int step = rest > 0 ? 1 : -1;
                        if (px[i] + step >= 0 && px[i] + step <= 255) {
                            px[i] += step;
                            rest -= step;
                        }
                    }
                    for (int i = 0; i < n; i++) {
                        dst[((size_t)(y * factor + i / factor) * big.w + x * factor + i % factor) * 4 + channel] = (uint8_t)px[i];
                    }
                }
            }
        });
    }

    Plane Channel(const uint8_t *rgba, int w, int h, int c)
    {
        Plane p(w, h);
        for (size_t i = 0; i < p.v.size(); i++) {
            p.v[i] = rgba[i * 4 + c];
        }
        return p;
    }

    Plane Luma(const Plane *c)
    {
        Plane p(c[0].w, c[0].h);
        for (size_t i = 0; i < p.v.size(); i++) {
            p.v[i] = 0.299f * c[0].v[i] + 0.587f * c[1].v[i] + 0.114f * c[2].v[i];
        }
        return p;
    }

    int Pack565(const float *c)
    {
        const int r = std::min(31, std::max(0, (int)(c[0] * 31 / 255 + 0.5f)));
        const int g = std::min(63, std::max(0, (int)(c[1] * 63 / 255 + 0.5f)));
        const int b = std::min(31, std::max(0, (int)(c[2] * 31 / 255 + 0.5f)));
        return r << 11 | g << 5 | b;
    }

    void Unpack565(int v, int *c)
    {
        const int r = v >> 11, g = v >> 5 & 63, b = v & 31;
        c[0] = r << 3 | r >> 2;
        c[1] = g << 2 | g >> 4;
        c[2] = b << 3 | b >> 2;
    }

    // Chooses the index of each pixel and returns the error
    int Fit(const uint8_t (*px)[4], int c0, int c1, uint32_t& bits)
    {
        int p[4][3], error = 0;
        Unpack565(c0, p[0]);
        Unpack565(c1, p[1]);
        for (int i = 0; i < 3; i++) {
            p[2][i] = (2 * p[0][i] + p[1][i]) / 3;
            p[3][i] = (p[0][i] + 2 * p[1][i]) / 3;
        }
        bits = 0;
        for (int i = 0; i < 16; i++) {
            int best = 1 << 30, index = 0;
            for (int k = 0; k < 4; k++) {
                const int r = px[i][0] - p[k][0], g = px[i][1] - p[k][1], b = px[i][2] - p[k][2];
                const int d = 3 * r * r + 6 * g * g + b * b;
                if (d < best) {
                    best  = d;
                    index = k;
                }
            }
            error += best;
            bits |= (uint32_t)index << (2 * i);
        }
        return error;
    }

    void Store(uint8_t *out, int c0, int c1, uint32_t bits)
    {
        if (c0 < c1) {
            std::swap(c0, c1);
            bits ^= 0x55555555; // 0<->1 y 2<->3
        } else if (c0 == c1) {
            bits = 0; // with equal ends BC1 uses another palette
        }
        const uint8_t b[8] = {
            (uint8_t)c0, (uint8_t)(c0 >> 8), (uint8_t)c1, (uint8_t)(c1 >> 8), (uint8_t)bits, (uint8_t)(bits >> 8), (uint8_t)(bits >> 16),
            (uint8_t)(bits >> 24)};
        std::copy(b, b + 8, out);
    }

    void Block(const uint8_t (*px)[4], uint8_t *out)
    {
        float mean[3] = {}, cov[6] = {}, axis[3] = {1, 1, 1};

        for (int i = 0; i < 16; i++) {
            for (int c = 0; c < 3; c++) {
                mean[c] += px[i][c] / 16.0f;
            }
        }
        for (int i = 0; i < 16; i++) {
            const float r = px[i][0] - mean[0], g = px[i][1] - mean[1], b = px[i][2] - mean[2];
            cov[0] += r * r, cov[1] += r * g, cov[2] += r * b, cov[3] += g * g, cov[4] += g * b, cov[5] += b * b;
        }
        for (int n = 0; n < 6; n++) {
            const float x = cov[0] * axis[0] + cov[1] * axis[1] + cov[2] * axis[2];
            const float y = cov[1] * axis[0] + cov[3] * axis[1] + cov[4] * axis[2];
            const float z = cov[2] * axis[0] + cov[4] * axis[1] + cov[5] * axis[2];
            const float m = std::max(std::fabs(x), std::max(std::fabs(y), std::fabs(z)));
            if (m < 1e-6f) {
                break;
            }
            axis[0] = x / m, axis[1] = y / m, axis[2] = z / m;
        }
        const float len = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2];
        float       lo = 0, hi = 0;
        for (int i = 0; i < 16; i++) {
            const float t = ((px[i][0] - mean[0]) * axis[0] + (px[i][1] - mean[1]) * axis[1] + (px[i][2] - mean[2]) * axis[2]) / len;
            lo            = std::min(lo, t);
            hi            = std::max(hi, t);
        }
        float a[3], b[3];
        for (int c = 0; c < 3; c++) {
            a[c] = mean[c] + axis[c] * (hi - (hi - lo) / 16);
            b[c] = mean[c] + axis[c] * (lo + (hi - lo) / 16);
        }
        int      c0 = Pack565(a), c1 = Pack565(b);
        uint32_t bits;
        int      error = Fit(px, c0, c1, bits);
        // Least squares: with the indices fixed, looks for better ends
        for (int n = 0; n < 2 && c0 != c1; n++) {
            static const float weight[4] = {1, 0, 2 / 3.0f, 1 / 3.0f};
            float              aa = 0, ab = 0, bb = 0, ax[3] = {}, bx[3] = {};
            for (int i = 0; i < 16; i++) {
                const float u = weight[bits >> (2 * i) & 3], v = 1 - u;
                aa += u * u, ab += u * v, bb += v * v;
                for (int c = 0; c < 3; c++) {
                    ax[c] += u * px[i][c];
                    bx[c] += v * px[i][c];
                }
            }
            const float det = aa * bb - ab * ab;
            if (std::fabs(det) < 1e-4f) {
                break;
            }
            for (int c = 0; c < 3; c++) {
                a[c] = (ax[c] * bb - bx[c] * ab) / det;
                b[c] = (bx[c] * aa - ax[c] * ab) / det;
            }
            uint32_t  tryBits;
            const int d0 = Pack565(a), d1 = Pack565(b), e = Fit(px, d0, d1, tryBits);
            if (e >= error) {
                break;
            }
            c0 = d0, c1 = d1, bits = tryBits, error = e;
        }
        Store(out, c0, c1, bits);
    }
} // namespace

std::vector<uint8_t> HD_Double(const uint8_t *rgba, int w, int h)
{
    const Plane in[3] = {Channel(rgba, w, h, 0), Channel(rgba, w, h, 1), Channel(rgba, w, h, 2)};
    const Plane soft[3] = {Blur(in[0]), Blur(in[1]), Blur(in[2])};
    Plane       up[3]   = {Up(in[0]), Up(in[1]), Up(in[2])};
    const Plane guide = Luma(up), base = Luma(soft);
    // Gain of the detail: 1 repeats the fine contrast that the original already has at its own scale
    const float gain = 0.9f;
    const int   W = w * 2, H = h * 2, R = 3;
    Plane       sum[3] = {Plane(W, H), Plane(W, H), Plane(W, H)};

    // Each 2x2 block looks nearby for a similar piece of the original and copies its detail.
    std::vector<int> pick((size_t)w * h);
    Parallel(h, [&](int a, int b) {
        for (int y = a; y < b; y++) {
            for (int x = 0; x < w; x++) {
                float patch[36], best = 1e30f;
                for (int i = 0; i < 36; i++) {
                    patch[i] = guide.at(2 * x - 2 + i % 6, 2 * y - 2 + i / 6);
                }
                for (int dy = -R; dy <= R; dy++) {
                    for (int dx = -R; dx <= R; dx++) {
                        float d = 6.0f * (dx * dx + dy * dy);
                        for (int j = 0; j < 6 && d < best; j++) {
                            for (int i = 0; i < 6; i++) {
                                const float e = patch[j * 6 + i] - base.at(x + dx - 2 + i, y + dy - 2 + j);
                                d += e * e;
                            }
                        }
                        if (d < best) {
                            best                     = d;
                            pick[(size_t)y * w + x] = (dy + R) * 16 + dx + R;
                        }
                    }
                }
            }
        }
    });
    // Mix of 4x4 pieces with more weight at the center
    static const float tent[4] = {0.25f, 0.75f, 0.75f, 0.25f};
    Parallel(H, [&](int a, int b) {
        for (int Y = a; Y < b; Y++) {
            for (int X = 0; X < W; X++) {
                float s[3] = {};
                for (int k = 0; k < 4; k++) {
                    // Pieces that cover this pixel: its own and the closest neighbor in each axis
                    const int bx = ((X >> 1) + ((k & 1) ? ((X & 1) ? 1 : -1) : 0)), by = ((Y >> 1) + ((k & 2) ? ((Y & 1) ? 1 : -1) : 0));
                    const int ox = X - (2 * bx - 1), oy = Y - (2 * by - 1);
                    const int m  = pick[(size_t)(by & (h - 1)) * w + (bx & (w - 1))];
                    const int sx = bx + (m & 15) - R + ox - 1, sy = by + (m >> 4) - R + oy - 1;
                    const float t = tent[ox] * tent[oy];
                    for (int c = 0; c < 3; c++) {
                        s[c] += t * (in[c].at(sx, sy) - soft[c].at(sx, sy));
                    }
                }
                for (int c = 0; c < 3; c++) {
                    sum[c].v[(size_t)Y * W + X] = s[c];
                }
            }
        }
    });

    std::vector<uint8_t> out((size_t)W * H * 4, 255);
    for (int c = 0; c < 3; c++) {
        for (size_t i = 0; i < up[c].v.size(); i++) {
            up[c].v[i] += gain * sum[c].v[i];
        }
        Project(up[c], in[c], true);
        Project(up[c], in[c], true);
        Project(up[c], in[c], false);
        Quantize(up[c], rgba, c, 2, out.data());
    }
    return out;
}

void HD_EncodeBC1(const uint8_t *rgba, int w, int h, std::vector<uint8_t>& out)
{
    const int    bw = (w + 3) / 4, bh = (h + 3) / 4;
    const size_t start = out.size();

    out.resize(start + (size_t)bw * bh * 8);
    Parallel(bh, [&](int a, int b) {
        for (int y = a; y < b; y++) {
            for (int x = 0; x < bw; x++) {
                uint8_t px[16][4];
                for (int i = 0; i < 16; i++) {
                    const int sx = std::min(w - 1, x * 4 + i % 4), sy = std::min(h - 1, y * 4 + i / 4);
                    std::copy_n(rgba + ((size_t)sy * w + sx) * 4, 4, px[i]);
                }
                Block(px, &out[start + ((size_t)y * bw + x) * 8]);
            }
        }
    });
}

void HD_ApplyTable(uint8_t *blocks, size_t size, const uint8_t table[256])
{
    for (size_t i = 0; i + 8 <= size; i += 8) {
        uint8_t *b = blocks + i;
        int      e[2];
        for (int k = 0; k < 2; k++) {
            int c[3];
            Unpack565(b[2 * k] | b[2 * k + 1] << 8, c);
            const float f[3] = {(float)table[c[0]], (float)table[c[1]], (float)table[c[2]]};
            e[k]             = Pack565(f);
        }
        Store(b, e[0], e[1], b[4] | b[5] << 8 | b[6] << 16 | (uint32_t)b[7] << 24);
    }
}
