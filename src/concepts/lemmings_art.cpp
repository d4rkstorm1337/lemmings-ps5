// Lemmings PS5 - HD procedural art (1920x900 textures): four themes, smooth vector-like detail.
#include "concepts/lemmings_art.hpp"
#include "concepts/lemmings_levels.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace lemmings
{
namespace
{
struct Rgb
{
    float r = 0.0f, g = 0.0f, b = 0.0f;
};
inline Rgb rgb(std::uint32_t hex)
{
    return {static_cast<float>((hex >> 16) & 0xff) / 255.0f,
            static_cast<float>((hex >> 8) & 0xff) / 255.0f,
            static_cast<float>(hex & 0xff) / 255.0f};
}
inline Rgb mix(Rgb a, Rgb b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
inline Rgb add(Rgb a, Rgb b, float t)
{
    return {a.r + b.r * t, a.g + b.g * t, a.b + b.b * t};
}
inline float smooth(float a, float b, float x)
{
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
inline float fractf(float x) { return x - std::floor(x); }
inline std::uint32_t hash_u32(int x, int y, std::uint32_t seed = 0)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u + seed * 2246822519u + 1013904223u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hash01(int x, int y, std::uint32_t seed = 0)
{
    return static_cast<float>(hash_u32(x, y, seed) & 0xffffffu) / 16777215.0f;
}
inline float vnoise(float x, float y, std::uint32_t seed = 0)
{
    const int ix = static_cast<int>(std::floor(x));
    const int iy = static_cast<int>(std::floor(y));
    float fx = x - static_cast<float>(ix);
    float fy = y - static_cast<float>(iy);
    fx = fx * fx * (3.0f - 2.0f * fx);
    fy = fy * fy * (3.0f - 2.0f * fy);
    const float a = hash01(ix, iy, seed);
    const float b = hash01(ix + 1, iy, seed);
    const float c = hash01(ix, iy + 1, seed);
    const float d = hash01(ix + 1, iy + 1, seed);
    return mix({a, 0, 0}, {b, 0, 0}, fx).r * (1.0f - fy) + mix({c, 0, 0}, {d, 0, 0}, fx).r * fy;
}
inline float vnoise2(float x, float y, std::uint32_t seed)
{
    return vnoise(x, y, seed) * 0.65f + vnoise(x * 2.1f + 3.1f, y * 2.1f - 1.7f, seed + 17) * 0.35f;
}

// ------------------------------------------------------------------ output
inline void put_hd(std::vector<std::uint8_t> &out, int x, int y, Rgb c, float alpha = 1.0f)
{
    if (x < 0 || x >= kTexW || y < 0 || y >= kTexH)
        return;
    const std::size_t i = (static_cast<std::size_t>(y) * kTexW + static_cast<std::size_t>(x)) * 4;
    out[i + 0] = static_cast<std::uint8_t>(std::clamp(c.r, 0.0f, 1.0f) * 255.0f + 0.5f);
    out[i + 1] = static_cast<std::uint8_t>(std::clamp(c.g, 0.0f, 1.0f) * 255.0f + 0.5f);
    out[i + 2] = static_cast<std::uint8_t>(std::clamp(c.b, 0.0f, 1.0f) * 255.0f + 0.5f);
    out[i + 3] = static_cast<std::uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f + 0.5f);
}
inline void blend_hd(std::vector<std::uint8_t> &out, int x, int y, Rgb c, float a)
{
    if (x < 0 || x >= kTexW || y < 0 || y >= kTexH || a <= 0.0f)
        return;
    const std::size_t i = (static_cast<std::size_t>(y) * kTexW + static_cast<std::size_t>(x)) * 4;
    out[i + 0] = static_cast<std::uint8_t>(std::clamp(out[i + 0] / 255.0f * (1 - a) + c.r * a, 0.0f, 1.0f) * 255.0f);
    out[i + 1] = static_cast<std::uint8_t>(std::clamp(out[i + 1] / 255.0f * (1 - a) + c.g * a, 0.0f, 1.0f) * 255.0f);
    out[i + 2] = static_cast<std::uint8_t>(std::clamp(out[i + 2] / 255.0f * (1 - a) + c.b * a, 0.0f, 1.0f) * 255.0f);
}
void star_splat(std::vector<std::uint8_t> &out, float lx, float ly, float radius, float intensity)
{
    const int cx = static_cast<int>(lx * kTexScale);
    const int cy = static_cast<int>(ly * kTexScale);
    const float r = radius * kTexScale;
    const int ir = static_cast<int>(std::ceil(r * 2.4f));
    for (int dy = -ir; dy <= ir; ++dy)
    {
        for (int dx = -ir; dx <= ir; ++dx)
        {
            const float d = std::sqrt(static_cast<float>(dx * dx + dy * dy));
            const float a = std::max(0.0f, 1.0f - d / r) * intensity;
            if (a > 0.0f)
                blend_hd(out, cx + dx, cy + dy, rgb(0xf4f7ff), a);
            const float spike = std::max(0.0f, 1.0f - std::abs(static_cast<float>(dx)) / (r * 3.2f)) *
                                std::max(0.0f, 1.0f - std::abs(static_cast<float>(dy)) / 1.2f) * intensity * 0.7f;
            const float spike2 = std::max(0.0f, 1.0f - std::abs(static_cast<float>(dy)) / (r * 3.2f)) *
                                 std::max(0.0f, 1.0f - std::abs(static_cast<float>(dx)) / 1.2f) * intensity * 0.7f;
            if (spike > 0.0f)
                blend_hd(out, cx + dx, cy + dy, rgb(0xf4f7ff), spike);
            if (spike2 > 0.0f)
                blend_hd(out, cx + dx, cy + dy, rgb(0xf4f7ff), spike2);
        }
    }
}

Rgb gradient_at(const float *ys, const std::uint32_t *hexes, int count, float y)
{
    if (y <= ys[0])
        return rgb(hexes[0]);
    for (int i = 1; i < count; ++i)
    {
        if (y <= ys[i])
            return mix(rgb(hexes[i - 1]), rgb(hexes[i]), (y - ys[i - 1]) / (ys[i] - ys[i - 1]));
    }
    return rgb(hexes[count - 1]);
}

// ================================================================== sunset HD
float ridge_far(float x) { return 160.0f + 17.0f * std::sin(x * 0.0135f + 0.9f) + 8.0f * std::sin(x * 0.034f + 2.1f) + 3.5f * std::sin(x * 0.081f + 0.4f); }
float ridge_mid(float x) { return 191.0f + 14.0f * std::sin(x * 0.019f + 3.4f) + 7.0f * std::sin(x * 0.052f + 0.7f) + 2.5f * std::sin(x * 0.11f); }
float ridge_near(float x) { return 222.0f + 10.0f * std::sin(x * 0.024f + 1.9f) + 5.0f * std::sin(x * 0.061f + 0.2f); }
float pines_cover(float x, float y)
{
    struct Pine { float cx, base, height, half; };
    static constexpr Pine kPines[] = {
        {112.0f, 252.0f, 37.0f, 13.0f}, {142.0f, 258.0f, 28.0f, 10.0f}, {178.0f, 246.0f, 34.0f, 12.0f},
        {214.0f, 258.0f, 25.0f, 9.0f},  {250.0f, 250.0f, 38.0f, 13.0f}, {296.0f, 256.0f, 27.0f, 10.0f},
        {338.0f, 251.0f, 33.0f, 12.0f}, {378.0f, 259.0f, 23.0f, 9.0f},  {438.0f, 250.0f, 35.0f, 12.0f},
        {476.0f, 256.0f, 26.0f, 10.0f}, {512.0f, 252.0f, 34.0f, 12.0f}, {552.0f, 254.0f, 29.0f, 11.0f},
        {612.0f, 254.0f, 31.0f, 12.0f}, {70.0f, 262.0f, 26.0f, 10.0f},  {384.0f, 262.0f, 22.0f, 9.0f},
    };
    float best = 0.0f;
    for (const Pine &p : kPines)
    {
        const float top = p.base - p.height;
        if (y < top || y > p.base + 2.0f)
            continue;
        const float t = (y - top) / p.height;
        const float half = p.half * (0.15f + 0.85f * t);
        const float dx = std::abs(x - p.cx);
        const float tier = std::abs(fractf(t * 3.6f + 0.5f) - 0.5f) * 2.0f;
        const float width = half * (0.70f + 0.30f * tier);
        if (dx <= width + 0.8f)
            best = std::max(best, std::clamp((width + 0.8f - dx) / 1.6f, 0.0f, 1.0f) * (1.0f - dx / std::max(width, 0.5f) * 0.4f));
    }
    return best;
}
void paint_sunset(std::vector<std::uint8_t> &out)
{
    constexpr float ys[] = {0.0f, 38.0f, 74.0f, 104.0f, 124.0f, 139.0f, 149.0f, 157.0f, 176.0f, 215.0f, 260.0f, 299.0f};
    constexpr std::uint32_t hex[] = {0x070c2b, 0x122457, 0x2a3a88, 0x5a4a9f, 0xa85e92, 0xeb8a78, 0xffc182, 0x7a4f7c, 0x3c2f63, 0x231d47, 0x151231, 0x0b0a1f};
    const Rgb sun_core = rgb(0xfff6d8), sun_glow = rgb(0xffb46e), cloud_light = rgb(0xffd9dc), cloud_dark = rgb(0x8d6aa8), waterfall = rgb(0xc8f1ff);
    for (int ty = 0; ty < kTexH; ++ty)
    {
        const float ly = (ty + 0.5f) / kTexScale;
        for (int tx = 0; tx < kTexW; ++tx)
        {
            const float lx = (tx + 0.5f) / kTexScale;
            Rgb c = gradient_at(ys, hex, 12, ly);
            // soft swirling cloud bands
            const float cl1 = vnoise2(lx * 0.018f, ly * 0.09f, 51);
            const float cl2 = std::sin(lx * 0.045f + 1.7f * std::sin(ly * 0.07f) + 1.0f) * 0.5f + 0.5f;
            const float cloud = smooth(0.56f, 0.80f, cl1 * 0.65f + cl2 * 0.35f) *
                                smooth(40.0f, 58.0f, ly) * (1.0f - smooth(96.0f, 132.0f, ly));
            if (cloud > 0.005f)
            {
                const float lit = std::clamp(0.9f - (ly - 48.0f) * 0.007f + 0.25f * (cl2 - 0.5f), 0.0f, 1.0f);
                c = mix(c, mix(cloud_dark, cloud_light, lit), cloud * 0.62f);
            }
            // sun
            const float sdx = lx - 478.0f, sdy = ly - 96.0f;
            const float sd = std::sqrt(sdx * sdx + sdy * sdy);
            c = add(c, sun_glow, 0.44f * std::exp(-sd / 46.0f));
            if (sd < 29.0f)
            {
                const float rim = 1.0f - smooth(26.5f, 28.8f, sd);
                c = mix(c, mix(rgb(0xffd99a), sun_core, 1.0f - smooth(10.0f, 26.0f, sd)), rim);
            }
            // mountain layers with anti-aliased silhouettes
            const float far_y = ridge_far(lx);
            const float fm = smooth(far_y - 0.7f, far_y + 0.7f, ly);
            if (fm > 0.0f)
            {
                const float depth = std::clamp((ly - far_y) / 95.0f, 0.0f, 1.0f);
                Rgb m = mix(rgb(0x8a78bd), rgb(0x51498c), depth);
                const float snow = (1.0f - smooth(0.0f, 7.0f, ly - far_y)) * (1.0f - smooth(148.0f, 158.0f, far_y));
                m = mix(m, rgb(0xe9def7), snow * 0.7f);
                c = mix(c, m, fm * (0.85f - 0.15f * depth));
            }
            const float mid_y = ridge_mid(lx);
            const float mm = smooth(mid_y - 0.7f, mid_y + 0.7f, ly);
            if (mm > 0.0f)
            {
                const float depth = std::clamp((ly - mid_y) / 80.0f, 0.0f, 1.0f);
                c = mix(c, mix(rgb(0x473a7b), rgb(0x27224f), depth), mm * 0.92f);
            }
            const float near_y = ridge_near(lx);
            const float nm = smooth(near_y - 0.7f, near_y + 0.7f, ly);
            if (nm > 0.0f)
            {
                const float depth = std::clamp((ly - near_y) / 70.0f, 0.0f, 1.0f);
                c = mix(c, mix(rgb(0x231f4c), rgb(0x12102d), depth), nm * 0.95f);
            }
            // waterfall ribbon
            {
                const float wfx = 418.0f + 3.0f * std::sin(ly * 0.09f);
                const float wd = std::abs(lx - wfx);
                if (ly > 146.0f && ly < 268.0f && wd < 6.0f)
                {
                    const float streak = 0.55f + 0.45f * std::sin(ly * 0.55f + lx * 1.3f + 2.5f * vnoise(lx * 0.4f, ly * 0.25f, 71));
                    const float edge = 1.0f - smooth(2.0f, 6.0f, wd);
                    c = mix(c, waterfall, edge * (0.35f + 0.45f * streak) * smooth(146.0f, 152.0f, ly));
                }
                if (ly > 248.0f && ly < 280.0f)
                {
                    const float md = std::sqrt((lx - 418.0f) * (lx - 418.0f) + (ly - 262.0f) * (ly - 262.0f));
                    if (md < 24.0f)
                        c = add(c, rgb(0xcfeaff), 0.24f * std::pow(1.0f - md / 24.0f, 2.0f));
                }
            }
            // dark pine valley
            if (ly > 242.0f)
            {
                c = mix(c, rgb(0x0c0b22), smooth(242.0f, 270.0f, ly) * 0.92f);
                const float cover = pines_cover(lx, ly);
                if (cover > 0.0f)
                    c = mix(c, mix(rgb(0x12102e), rgb(0x22204f), cover * 0.9f), cover);
            }
            // subtle film grain
            c = add(c, {1.0f, 0.9f, 0.85f}, (vnoise(lx * 2.3f, ly * 2.3f, 91) - 0.5f) * 0.025f);
            put_hd(out, tx, ty, c);
        }
    }
    // stars + a few clouds highlight sparks in the night sky
    for (int i = 0; i < 90; ++i)
    {
        const float sx = 48.0f + hash01(i, 1, 701) * 560.0f;
        const float sy = 8.0f + hash01(i, 2, 701) * 108.0f;
        const float fade = 1.0f - smooth(40.0f, 115.0f, sy);
        if (sy > 100.0f || (std::abs(sx - 478.0f) < 32.0f && std::abs(sy - 96.0f) < 32.0f))
            continue;
        const float r = 0.18f + hash01(i, 3, 701) * 0.34f;
        star_splat(out, sx, sy, r, (0.35f + 0.6f * hash01(i, 4, 701)) * fade);
    }
}

// ====================================================================== ice HD
void paint_ice(std::vector<std::uint8_t> &out)
{
    constexpr float ys[] = {0.0f, 50.0f, 120.0f, 190.0f, 250.0f, 299.0f};
    constexpr std::uint32_t hex[] = {0x03051a, 0x081537, 0x0d214d, 0x112a5a, 0x091a3a, 0x040a1e};
    for (int ty = 0; ty < kTexH; ++ty)
    {
        const float ly = (ty + 0.5f) / kTexScale;
        for (int tx = 0; tx < kTexW; ++tx)
        {
            const float lx = (tx + 0.5f) / kTexScale;
            Rgb c = gradient_at(ys, hex, 6, ly);
            const float gd = std::sqrt((lx - 340.0f) * (lx - 340.0f) + (ly - 150.0f) * (ly - 150.0f));
            c = add(c, rgb(0x2a6a9a), 0.38f * std::exp(-gd / 150.0f));
            c = add(c, rgb(0x57c8e8), 0.13f * std::exp(-gd / 70.0f));
            // Aurora curtains.
            const float au = std::sin(lx * 0.022f + 0.8f * std::sin(ly * 0.03f) + 0.6f * vnoise(lx * 0.08f, ly * 0.08f, 111));
            const float ribbon = std::pow(std::max(0.0f, 0.55f + 0.45f * au), 5.0f) *
                                 (1.0f - smooth(20.0f, 120.0f, ly)) * smooth(0.0f, 24.0f, ly);
            c = add(c, mix(rgb(0x3ec8c0), rgb(0x7a6bff), 0.5f + 0.5f * std::sin(lx * 0.03f)), ribbon * 0.35f);
            // Frozen pillars in the distance.
            const float p1 = 120.0f + 8.0f * std::sin(ly * 0.05f);
            const float p2 = 520.0f + 10.0f * std::sin(ly * 0.04f + 1.0f);
            const float d1 = std::abs(lx - p1) - (20.0f - ly * 0.02f);
            const float d2 = std::abs(lx - p2) - (24.0f - ly * 0.025f);
            const float pd = std::min(d1, d2);
            if (ly < 260.0f && pd < 1.0f)
                c = mix(c, rgb(0x17325f), (1.0f - smooth(-1.0f, 1.0f, pd)) * 0.6f);
            // Ice ribbon waterfall.
            const float rx = 398.0f + 24.0f * std::sin(ly * 0.024f + 0.4f);
            const float rd = std::abs(lx - rx);
            if (rd < 28.0f && ly > 18.0f && ly < 252.0f)
                c = add(c, rgb(0x3a9ac9), (1.0f - smooth(0.0f, 28.0f, rd)) * 0.26f * (0.6f + 0.4f * std::sin(ly * 0.11f)));
            c = add(c, Rgb{0.8f, 0.95f, 1.0f}, (vnoise(lx * 1.9f, ly * 1.9f, 113) - 0.5f) * 0.035f);
            put_hd(out, tx, ty, c);
        }
    }
    for (int i = 0; i < 130; ++i)
    {
        const float sx = 40.0f + hash01(i, 11, 811) * 560.0f;
        const float sy = 16.0f + hash01(i, 12, 811) * 256.0f;
        star_splat(out, sx, sy, 0.14f + hash01(i, 13, 811) * 0.28f, 0.22f + 0.45f * hash01(i, 14, 811));
    }
}

// ===================================================================== dirt HD
void paint_dirt(std::vector<std::uint8_t> &out)
{
    constexpr float ys[] = {0.0f, 40.0f, 110.0f, 180.0f, 250.0f, 299.0f};
    constexpr std::uint32_t hex[] = {0x05061a, 0x0a0e2a, 0x121a46, 0x182253, 0x0c1230, 0x06081c};
    for (int ty = 0; ty < kTexH; ++ty)
    {
        const float ly = (ty + 0.5f) / kTexScale;
        for (int tx = 0; tx < kTexW; ++tx)
        {
            const float lx = (tx + 0.5f) / kTexScale;
            Rgb c = gradient_at(ys, hex, 6, ly);
            const float n = vnoise2(lx * 0.03f, ly * 0.03f, 133);
            const float r1 = 170.0f + 28.0f * std::sin(lx * 0.012f + 0.5f) + 10.0f * std::sin(lx * 0.04f);
            const float m1 = smooth(r1 - 1.0f, r1 + 1.0f, ly + (n - 0.5f) * 16.0f);
            if (m1 > 0.0f)
                c = mix(c, mix(rgb(0x0d1230), rgb(0x090c24), m1 * 0.7f), m1 * 0.85f);
            const float r2 = 215.0f + 20.0f * std::sin(lx * 0.02f + 2.2f) + 8.0f * std::sin(lx * 0.06f);
            const float m2 = smooth(r2 - 1.0f, r2 + 1.0f, ly + (n - 0.5f) * 12.0f);
            if (m2 > 0.0f)
                c = mix(c, rgb(0x06081d), m2 * 0.88f);
            // stalactites silhouettes
            for (int k = 0; k < 9; ++k)
            {
                const float cx = 70.0f + k * 62.0f + 18.0f * std::sin(k * 2.3f);
                const float h = 28.0f + 22.0f * fractf(std::sin(k * 12.9898f) * 43758.5453f);
                const float half = 14.0f * (1.0f - ly / h);
                if (ly < h + 1.0f)
                {
                    const float edge = smooth(half + 0.7f, half - 0.7f, std::abs(lx - cx));
                    if (edge > 0.0f)
                        c = mix(c, rgb(0x040516), edge * 0.9f);
                }
            }
            const float gd = std::sqrt((lx - 525.0f) * (lx - 525.0f) + (ly - 235.0f) * (ly - 235.0f));
            c = add(c, rgb(0xff9d4d), 0.14f * std::exp(-gd / 85.0f));
            c = add(c, Rgb{0.85f, 0.82f, 0.95f}, (vnoise(lx * 2.1f, ly * 2.1f, 137) - 0.5f) * 0.03f);
            put_hd(out, tx, ty, c);
        }
    }
    for (int i = 0; i < 90; ++i)
    {
        const float sx = 40.0f + hash01(i, 21, 911) * 560.0f;
        const float sy = 24.0f + hash01(i, 22, 911) * 250.0f;
        star_splat(out, sx, sy, 0.12f + hash01(i, 23, 911) * 0.25f, 0.18f + 0.35f * hash01(i, 24, 911));
    }
}

// ==================================================================== brick HD
void paint_brick(std::vector<std::uint8_t> &out)
{
    constexpr float ys[] = {0.0f, 50.0f, 105.0f, 150.0f, 180.0f, 230.0f, 299.0f};
    constexpr std::uint32_t hex[] = {0x040823, 0x0b1640, 0x1b2f6f, 0x314996, 0x3d4178, 0x191b44, 0x080a22};
    for (int ty = 0; ty < kTexH; ++ty)
    {
        const float ly = (ty + 0.5f) / kTexScale;
        for (int tx = 0; tx < kTexW; ++tx)
        {
            const float lx = (tx + 0.5f) / kTexScale;
            Rgb c = gradient_at(ys, hex, 7, ly);
            // night clouds
            const float cl = vnoise2(lx * 0.016f, ly * 0.10f, 211) * 0.6f +
                             (std::sin(lx * 0.04f + 1.4f * std::sin(ly * 0.06f)) * 0.5f + 0.5f) * 0.4f;
            const float cloud = smooth(0.58f, 0.82f, cl) * smooth(20.0f, 50.0f, ly) * (1.0f - smooth(105.0f, 152.0f, ly));
            if (cloud > 0.0f)
                c = mix(c, rgb(0x5f70b0), cloud * 0.30f);
            // moon
            const float mx = lx - 512.0f, my = ly - 62.0f;
            const float d1 = std::sqrt(mx * mx + my * my);
            const float d2 = std::sqrt((mx - 9.0f) * (mx - 9.0f) + (my + 4.0f) * (my + 4.0f));
            c = add(c, rgb(0xffe9a8), 0.26f * std::exp(-d1 / 30.0f));
            const float moonA = (1.0f - smooth(16.5f, 18.0f, d1)) * smooth(14.0f, 16.0f, d2);
            if (moonA > 0.0f)
                c = mix(c, mix(rgb(0xfff5d0), rgb(0xffe09a), smooth(-14.0f, 14.0f, mx)), moonA);
            // distant castle silhouettes
            auto tower = [&](float tx0, float tw, float th) {
                const float top = 236.0f - th;
                if (lx >= tx0 - 0.6f && lx <= tx0 + tw + 0.6f && ly >= top - 0.6f && ly <= 238.0f)
                {
                    const float crenel = (ly >= top + 6.0f || std::fmod(lx - tx0, 8.0f) < 4.0f) ? 1.0f : 0.0f;
                    const float edge = smooth(0.0f, 0.8f, lx - (tx0 - 0.6f)) * smooth(0.0f, 0.8f, tx0 + tw + 0.6f - lx) *
                                       smooth(0.0f, 0.8f, ly - (top - 0.6f));
                    if (crenel > 0.0f)
                        c = mix(c, rgb(0x0a0f2c), 0.88f * edge);
                }
            };
            tower(150.0f, 26.0f, 54.0f);
            tower(196.0f, 16.0f, 34.0f);
            tower(436.0f, 28.0f, 58.0f);
            tower(478.0f, 18.0f, 32.0f);
            if (ly > 236.0f)
                c = mix(c, rgb(0x080b22), smooth(236.0f, 272.0f, ly) * 0.94f);
            // lit windows
            for (float wx : {162.0f, 448.0f})
            {
                for (float wy : {204.0f, 220.0f})
                {
                    const float dx = std::abs(lx - wx), dy = std::abs(ly - wy);
                    if (dx < 2.2f && dy < 3.4f)
                        c = mix(c, rgb(0xffc857), (1.0f - smooth(1.2f, 2.2f, dx)) * (1.0f - smooth(2.2f, 3.4f, dy)) * 0.92f);
                }
            }
            c = add(c, Rgb{0.85f, 0.85f, 1.0f}, (vnoise(lx * 2.1f, ly * 2.1f, 213) - 0.5f) * 0.025f);
            put_hd(out, tx, ty, c);
        }
    }
    for (int i = 0; i < 140; ++i)
    {
        const float sx = 40.0f + hash01(i, 31, 1011) * 560.0f;
        const float sy = 8.0f + hash01(i, 32, 1011) * 138.0f;
        const float fade = 1.0f - smooth(100.0f, 150.0f, sy);
        if (fade <= 0.0f)
            continue;
        star_splat(out, sx, sy, 0.15f + hash01(i, 33, 1011) * 0.30f, (0.28f + 0.62f * hash01(i, 34, 1011)) * fade);
    }
}

// ==================================================================== desert HD
void paint_desert(std::vector<std::uint8_t> &out)
{
    constexpr float ys[] = {0.0f, 55.0f, 110.0f, 150.0f, 175.0f, 210.0f, 260.0f, 299.0f};
    constexpr std::uint32_t hex[] = {0x123a7a, 0x2a6aa8, 0x7aa6c8, 0xf2b673, 0xffd18a, 0xc9783f, 0x8a4a24, 0x4a2414};
    for (int ty = 0; ty < kTexH; ++ty)
    {
        const float ly = (ty + 0.5f) / kTexScale;
        for (int tx = 0; tx < kTexW; ++tx)
        {
            const float lx = (tx + 0.5f) / kTexScale;
            Rgb c = gradient_at(ys, hex, 8, ly);
            // wispy clouds
            const float cl = vnoise2(lx * 0.022f, ly * 0.11f, 1201) * 0.6f +
                             (std::sin(lx * 0.04f + 1.3f * std::sin(ly * 0.07f)) * 0.5f + 0.5f) * 0.4f;
            const float cloud = smooth(0.58f, 0.82f, cl) * smooth(30.0f, 55.0f, ly) * (1.0f - smooth(100.0f, 145.0f, ly));
            if (cloud > 0.0f)
                c = mix(c, rgb(0xffe6cf), cloud * 0.45f);
            // low sun
            const float sd = std::sqrt((lx - 470.0f) * (lx - 470.0f) + (ly - 122.0f) * (ly - 122.0f));
            c = add(c, rgb(0xffd27a), 0.45f * std::exp(-sd / 55.0f));
            if (sd < 33.0f)
                c = mix(c, mix(rgb(0xffe9b0), rgb(0xfffbe6), 1.0f - smooth(10.0f, 32.0f, sd)),
                        (1.0f - smooth(30.0f, 34.0f, sd)));
            // distant pyramids
            auto pyramid = [&](float px, float base, float halfw, float ph) {
                if (ly > base) return;
                const float hgt = base - ph;
                if (ly < hgt) return;
                const float t = (base - ly) / ph; // 0 at base, 1 at top
                const float half = halfw * (1.0f - t);
                const float dx = lx - px;
                if (std::abs(dx) < half + 1.0f)
                {
                    const float inside = std::clamp((half - std::abs(dx)) / 1.2f, 0.0f, 1.0f);
                    const float lit = dx < 0.0f ? 0.55f : 1.0f;
                    Rgb pcol = mix(rgb(0xb5713f), rgb(0xe3a865), 0.35f + 0.5f * (1.0f - t) * lit);
                    pcol = mix(pcol, rgb(0x6e3a24), 0.25f * t);
                    c = mix(c, pcol, inside * 0.88f);
                }
            };
            pyramid(250.0f, 205.0f, 66.0f, 112.0f);
            pyramid(348.0f, 208.0f, 46.0f, 74.0f);
            pyramid(560.0f, 206.0f, 54.0f, 92.0f);
            // dunes
            const float d1 = 205.0f + 14.0f * std::sin(lx * 0.016f + 1.0f) + 6.0f * std::sin(lx * 0.045f + 2.0f);
            const float m1 = smooth(d1 - 1.2f, d1 + 1.2f, ly);
            if (m1 > 0.0f)
            {
                const float depth = std::clamp((ly - d1) / 80.0f, 0.0f, 1.0f);
                Rgb dcol = mix(rgb(0xf0b267), rgb(0xb96a35), depth);
                dcol = mix(dcol, rgb(0xffdf9f), (1.0f - smooth(0.0f, 6.0f, ly - d1)) * 0.55f);
                c = mix(c, dcol, m1);
            }
            const float d2 = 232.0f + 17.0f * std::sin(lx * 0.02f + 3.1f) + 7.0f * std::sin(lx * 0.055f + 0.4f);
            const float m2 = smooth(d2 - 1.2f, d2 + 1.2f, ly);
            if (m2 > 0.0f)
            {
                const float depth = std::clamp((ly - d2) / 60.0f, 0.0f, 1.0f);
                Rgb dcol = mix(rgb(0xdc8f4f), rgb(0x8f4c28), depth);
                dcol = mix(dcol, rgb(0xffce8a), (1.0f - smooth(0.0f, 5.0f, ly - d2)) * 0.45f);
                // wind ripples
                dcol = mix(dcol, rgb(0xffd9a0), (0.5f + 0.5f * std::sin(ly * 1.6f + 2.0f * std::sin(lx * 0.12f))) * 0.10f);
                c = mix(c, dcol, m2);
            }
            const float d3 = 266.0f + 15.0f * std::sin(lx * 0.024f + 5.0f) + 5.0f * std::sin(lx * 0.06f);
            const float m3 = smooth(d3 - 1.2f, d3 + 1.2f, ly);
            if (m3 > 0.0f)
            {
                const float depth = std::clamp((ly - d3) / 40.0f, 0.0f, 1.0f);
                c = mix(c, mix(rgb(0xb56a38), rgb(0x5f321a), depth), m3);
            }
            // faint palm silhouettes on the left dune
            for (int k = 0; k < 4; ++k)
            {
                const float px = 86.0f + k * 13.0f + 6.0f * std::sin(k * 2.1f);
                const float baseY = 226.0f - k * 3.0f;
                const float lean = std::sin(k * 1.7f) * 5.0f;
                const float trunkW = 1.0f + (ly - (baseY - 26.0f)) * 0.02f;
                if (ly > baseY - 26.0f && ly < baseY && std::abs(lx - (px + lean * (baseY - ly) / 26.0f)) < trunkW)
                    c = mix(c, rgb(0x3a2416), 0.85f);
                const float fy = baseY - 26.0f;
                for (int f = 0; f < 5; ++f)
                {
                    const float a = -2.6f + f * 0.55f;
                    const float u = (lx - px) * std::cos(a) + (ly - fy) * std::sin(a);
                    const float v = -(lx - px) * std::sin(a) + (ly - fy) * std::cos(a);
                    if (u > -1.0f && u < 12.0f && std::abs(v) < (1.0f - std::clamp(u / 12.0f, 0.0f, 1.0f) * 0.85f) * 2.2f)
                        c = mix(c, rgb(0x2d4a2a), 0.82f);
                }
            }
            c = add(c, {1.0f, 0.85f, 0.65f}, (vnoise(lx * 2.2f, ly * 2.2f, 1211) - 0.5f) * 0.03f);
            put_hd(out, tx, ty, c);
        }
    }
    for (int i = 0; i < 70; ++i)
    {
        const float sx = 30.0f + hash01(i, 1, 1231) * 580.0f;
        const float sy = 20.0f + hash01(i, 2, 1231) * 100.0f;
        star_splat(out, sx, sy, 0.12f + hash01(i, 3, 1231) * 0.2f, 0.16f + 0.25f * hash01(i, 4, 1231));
    }
}

// ======================================================================= sea HD
void paint_sea(std::vector<std::uint8_t> &out)
{
    constexpr float ys[] = {0.0f, 45.0f, 110.0f, 180.0f, 250.0f, 299.0f};
    constexpr std::uint32_t hex[] = {0x146a9a, 0x0e5686, 0x0b4472, 0x083258, 0x062444, 0x03162f};
    for (int ty = 0; ty < kTexH; ++ty)
    {
        const float ly = (ty + 0.5f) / kTexScale;
        for (int tx = 0; tx < kTexW; ++tx)
        {
            const float lx = (tx + 0.5f) / kTexScale;
            Rgb c = gradient_at(ys, hex, 6, ly);
            // bright surface near the top
            c = add(c, rgb(0x7fe6e0), 0.22f * std::exp(-ly / 60.0f) * (0.6f + 0.4f * std::sin(lx * 0.02f)));
            // god rays from the surface
            for (int k = 0; k < 6; ++k)
            {
                const float x0 = 70.0f + k * 100.0f + 25.0f * std::sin(k * 2.2f);
                const float slope = -0.35f + 0.14f * std::sin(k * 1.3f);
                const float center = x0 + (ly - 40.0f) * slope;
                const float width = 14.0f + ly * 0.16f;
                const float ray = std::exp(-std::pow((lx - center) / width, 2.0f)) *
                                  (1.0f - smooth(20.0f, 240.0f, ly)) * smooth(0.0f, 30.0f, ly);
                c = add(c, rgb(0x8fe8f0), ray * 0.16f);
            }
            // subtle caustic shimmer
            const float ca = std::sin(lx * 0.11f + ly * 0.07f + 2.0f * std::sin(lx * 0.04f)) *
                             std::sin(ly * 0.12f - lx * 0.035f);
            c = add(c, rgb(0x5fd0e0), std::max(0.0f, ca) * 0.05f * (1.0f - smooth(20.0f, 160.0f, ly)));
            // distant reef ridges
            const float r1 = 210.0f + 16.0f * std::sin(lx * 0.02f + 0.6f) + 8.0f * std::sin(lx * 0.06f + 2.0f) + 10.0f * vnoise(lx * 0.05f, 0.0f, 1301);
            const float m1 = smooth(r1 - 1.5f, r1 + 1.5f, ly);
            if (m1 > 0.0f)
                c = mix(c, mix(rgb(0x0c3a60), rgb(0x082a4c), smooth(r1, 290.0f, ly)), m1 * 0.8f);
            const float r2 = 250.0f + 18.0f * std::sin(lx * 0.025f + 2.4f) + 12.0f * vnoise(lx * 0.07f, 3.0f, 1303);
            const float m2 = smooth(r2 - 1.5f, r2 + 1.5f, ly);
            if (m2 > 0.0f)
                c = mix(c, rgb(0x061e3a), m2 * 0.9f);
            // coral fans silhouettes
            for (int k = 0; k < 7; ++k)
            {
                const float cx = 70.0f + k * 84.0f + 22.0f * std::sin(k * 1.9f);
                const float top = 232.0f - 26.0f * fractf(std::sin(k * 7.13f) * 91.7f);
                if (ly > top && ly < 270.0f)
                {
                    const float spread = 14.0f * (ly - top) / (270.0f - top);
                    const float fingers = std::sin((lx - cx) * 0.8f + k) * 0.5f + 0.5f;
                    if (std::abs(lx - cx) < spread * (0.45f + 0.55f * fingers))
                    {
                        const float a = std::clamp((spread - std::abs(lx - cx)) / 2.0f, 0.0f, 1.0f);
                        c = mix(c, mix(rgb(0x164a6a), rgb(0x2a7a86), fingers * 0.6f), a * 0.55f);
                    }
                }
            }
            c = add(c, {0.7f, 0.95f, 1.0f}, (vnoise(lx * 2.0f, ly * 2.0f, 1311) - 0.5f) * 0.028f);
            put_hd(out, tx, ty, c);
        }
    }
    for (int i = 0; i < 110; ++i)
    {
        const float sx = 30.0f + hash01(i, 1, 1331) * 580.0f;
        const float sy = 12.0f + hash01(i, 2, 1331) * 260.0f;
        star_splat(out, sx, sy, 0.10f + hash01(i, 3, 1331) * 0.28f, 0.12f + 0.28f * hash01(i, 4, 1331));
    }
}

// ================================================================== mountain HD
void paint_mountain(std::vector<std::uint8_t> &out)
{
    constexpr float ys[] = {0.0f, 60.0f, 115.0f, 155.0f, 180.0f, 230.0f, 299.0f};
    constexpr std::uint32_t hex[] = {0x1d5fa8, 0x4a90cc, 0x9ccce8, 0xe3f2fb, 0x9fbfd8, 0x4f738f, 0x243c52};
    auto m_ridge = [](float x, float base, float a1, float a2, float a3, float f1, float f2, float f3, float ph) {
        return base + a1 * std::sin(x * f1 + ph) + a2 * std::sin(x * f2 + ph * 1.7f) + a3 * std::abs(std::sin(x * f3 + ph * 0.6f));
    };
    for (int ty = 0; ty < kTexH; ++ty)
    {
        const float ly = (ty + 0.5f) / kTexScale;
        for (int tx = 0; tx < kTexW; ++tx)
        {
            const float lx = (tx + 0.5f) / kTexScale;
            Rgb c = gradient_at(ys, hex, 7, ly);
            // clouds
            const float cl = vnoise2(lx * 0.02f, ly * 0.12f, 1401) * 0.6f +
                             (std::sin(lx * 0.037f + 1.5f * std::sin(ly * 0.06f)) * 0.5f + 0.5f) * 0.4f;
            const float cloud = smooth(0.58f, 0.82f, cl) * smooth(28.0f, 52.0f, ly) * (1.0f - smooth(95.0f, 140.0f, ly));
            if (cloud > 0.0f)
                c = mix(c, mix(rgb(0xffffff), rgb(0xd8e8f6), smooth(50.0f, 110.0f, ly)), cloud * 0.72f);
            // sun
            const float sd = std::sqrt((lx - 505.0f) * (lx - 505.0f) + (ly - 68.0f) * (ly - 68.0f));
            c = add(c, rgb(0xfff4d0), 0.30f * std::exp(-sd / 40.0f));
            if (sd < 20.0f)
                c = mix(c, rgb(0xfffbe8), 1.0f - smooth(17.0f, 20.0f, sd));
            // far snowy range
            const float f1 = m_ridge(lx, 158.0f, 20.0f, 11.0f, 8.0f, 0.014f, 0.04f, 0.09f, 0.7f);
            const float m1 = smooth(f1 - 0.8f, f1 + 0.8f, ly);
            if (m1 > 0.0f)
            {
                const float depth = std::clamp((ly - f1) / 80.0f, 0.0f, 1.0f);
                Rgb mc = mix(rgb(0xb8cfe8), rgb(0x6f8fb8), depth);
                // snow on upper ridges
                const float snow = 1.0f - smooth(4.0f, 20.0f, ly - f1);
                const float side = std::sin(lx * 0.24f + ly * 0.05f);
                mc = mix(mc, mix(rgb(0xffffff), rgb(0xbcd5ee), 0.35f + 0.3f * side), snow * 0.85f);
                c = mix(c, mc, m1 * (0.92f - 0.18f * depth));
            }
            // middle range
            const float f2 = m_ridge(lx, 192.0f, 18.0f, 9.0f, 6.0f, 0.019f, 0.05f, 0.11f, 2.9f);
            const float m2 = smooth(f2 - 0.8f, f2 + 0.8f, ly);
            if (m2 > 0.0f)
            {
                const float depth = std::clamp((ly - f2) / 70.0f, 0.0f, 1.0f);
                Rgb mc = mix(rgb(0x7d9dc2), rgb(0x436284), depth);
                const float snow = (1.0f - smooth(3.0f, 14.0f, ly - f2)) * 0.9f;
                mc = mix(mc, rgb(0xf0f8ff), snow * 0.7f);
                mc = mix(mc, rgb(0x35506e), (0.5f + 0.5f * std::sin(lx * 0.31f + ly * 0.12f)) * 0.20f);
                c = mix(c, mc, m2 * 0.94f);
            }
            // near dark ridge and pine forest
            const float f3 = m_ridge(lx, 226.0f, 14.0f, 7.0f, 5.0f, 0.022f, 0.06f, 0.13f, 5.1f);
            const float m3 = smooth(f3 - 0.8f, f3 + 0.8f, ly);
            if (m3 > 0.0f)
                c = mix(c, mix(rgb(0x2f4f68), rgb(0x16304a), smooth(f3, 290.0f, ly)), m3 * 0.95f);
            if (ly > 246.0f)
            {
                c = mix(c, rgb(0x122a3e), smooth(246.0f, 274.0f, ly) * 0.9f);
                const float pines = pines_cover(lx * 1.15f + 30.0f, ly * 0.85f + 25.0f);
                if (pines > 0.0f)
                    c = mix(c, mix(rgb(0x0e2438), rgb(0x1d3f52), pines * 0.8f), pines * 0.8f);
            }
            c = add(c, {0.9f, 0.95f, 1.0f}, (vnoise(lx * 2.2f, ly * 2.2f, 1411) - 0.5f) * 0.025f);
            put_hd(out, tx, ty, c);
        }
    }
    for (int i = 0; i < 35; ++i)
    {
        const float sx = 30.0f + hash01(i, 1, 1431) * 580.0f;
        const float sy = 12.0f + hash01(i, 2, 1431) * 90.0f;
        star_splat(out, sx, sy, 0.1f + hash01(i, 3, 1431) * 0.18f, 0.12f + 0.2f * hash01(i, 4, 1431));
    }
}

// ==================================================================== jungle HD
void paint_jungle(std::vector<std::uint8_t> &out)
{
    constexpr float ys[] = {0.0f, 50.0f, 110.0f, 155.0f, 190.0f, 240.0f, 299.0f};
    constexpr std::uint32_t hex[] = {0x0b4a4e, 0x16705f, 0x3d9a5f, 0xc8dd72, 0x4f9a52, 0x1e5a38, 0x0c2c22};
    struct Leaf { float cx, cy, ang, len, wid; };
    static constexpr Leaf kLeaves[] = {
        {40.0f, -10.0f, 0.75f, 150.0f, 34.0f}, {120.0f, -20.0f, 1.15f, 130.0f, 28.0f},
        {620.0f, -10.0f, -0.80f, 155.0f, 36.0f}, {555.0f, -25.0f, -1.15f, 125.0f, 27.0f},
        {12.0f, 70.0f, 0.35f, 110.0f, 24.0f},  {628.0f, 78.0f, -0.35f, 115.0f, 25.0f},
    };
    for (int ty = 0; ty < kTexH; ++ty)
    {
        const float ly = (ty + 0.5f) / kTexScale;
        for (int tx = 0; tx < kTexW; ++tx)
        {
            const float lx = (tx + 0.5f) / kTexScale;
            Rgb c = gradient_at(ys, hex, 7, ly);
            // warm sun shafts
            for (int k = 0; k < 4; ++k)
            {
                const float x0 = 150.0f + k * 130.0f;
                const float center = x0 + (ly - 40.0f) * (0.18f + 0.05f * std::sin(k * 1.7f));
                const float width = 18.0f + ly * 0.2f;
                const float ray = std::exp(-std::pow((lx - center) / width, 2.0f)) * smooth(10.0f, 60.0f, ly) * (1.0f - smooth(120.0f, 250.0f, ly));
                c = add(c, rgb(0xfff2a8), ray * 0.14f);
            }
            // mist / haze
            const float mist = vnoise2(lx * 0.02f, ly * 0.06f, 1501);
            c = mix(c, rgb(0xd8e8b0), smooth(0.55f, 0.8f, mist) * 0.16f * smooth(90.0f, 170.0f, ly) * (1.0f - smooth(200.0f, 260.0f, ly)));
            // distant jungle hills
            const float r1 = 205.0f + 18.0f * std::sin(lx * 0.018f + 0.5f) + 9.0f * std::sin(lx * 0.05f + 2.2f);
            const float m1 = smooth(r1 - 1.2f, r1 + 1.2f, ly);
            if (m1 > 0.0f)
                c = mix(c, mix(rgb(0x2f7a4f), rgb(0x145034), smooth(r1, 290.0f, ly)), m1 * 0.86f);
            const float r2 = 240.0f + 16.0f * std::sin(lx * 0.024f + 2.8f) + 8.0f * std::sin(lx * 0.06f);
            const float m2 = smooth(r2 - 1.2f, r2 + 1.2f, ly);
            if (m2 > 0.0f)
                c = mix(c, mix(rgb(0x1e5c3b), rgb(0x0c2e22), smooth(r2, 295.0f, ly)), m2 * 0.94f);
            // giant tropical leaves in the foreground frame
            for (const Leaf &lf : kLeaves)
            {
                const float dx = lx - lf.cx, dy = ly - lf.cy;
                const float ca = std::cos(lf.ang), sa = std::sin(lf.ang);
                const float u = dx * ca + dy * sa;
                const float v = -dx * sa + dy * ca;
                if (u < 0.0f || u > lf.len)
                    continue;
                const float t = u / lf.len;
                const float half = lf.wid * std::sin(std::pow(t, 0.7f) * 3.14159f) * 0.92f;
                const float edge = half - std::abs(v);
                if (edge > -1.2f)
                {
                    const float a = std::clamp((edge + 1.2f) / 2.4f, 0.0f, 1.0f);
                    // midrib and veins
                    const float rib = 1.0f - smooth(0.6f, 1.8f, std::abs(v));
                    const float veins = 0.5f + 0.5f * std::sin(u * 0.25f + std::abs(v) * 0.18f);
                    Rgb lc = mix(rgb(0x0f3f33), rgb(0x1f6a4a), 0.35f + 0.35f * veins);
                    lc = mix(lc, rgb(0x2f8a5c), rib * 0.4f);
                    lc = mix(lc, rgb(0x123a30), smooth(0.2f, 0.0f, edge) * 0.4f);
                    c = mix(c, lc, a * 0.94f);
                }
            }
            c = add(c, {0.85f, 1.0f, 0.8f}, (vnoise(lx * 2.1f, ly * 2.1f, 1511) - 0.5f) * 0.03f);
            put_hd(out, tx, ty, c);
        }
    }
    for (int i = 0; i < 90; ++i)
    {
        const float sx = 30.0f + hash01(i, 1, 1531) * 580.0f;
        const float sy = 20.0f + hash01(i, 2, 1531) * 240.0f;
        blend_hd(out, static_cast<int>(sx * kTexScale), static_cast<int>(sy * kTexScale), rgb(0xfff2a8),
                 0.25f + 0.4f * hash01(i, 3, 1531));
    }
}

// ================================================================== HD terrain
inline bool solid_truth(const World &w, int x, int y)
{
    if (x < 0 || x >= kWorldW)
        return true;
    if (y < 0 || y >= kWorldH)
        return false;
    return w.cell(x, y) != Air;
}
inline float solid_field(const World &w, float lx, float ly)
{
    const float u = lx - 0.5f, v = ly - 0.5f;
    const int ix = static_cast<int>(std::floor(u)), iy = static_cast<int>(std::floor(v));
    float fx = std::clamp(u - static_cast<float>(ix), 0.0f, 1.0f);
    float fy = std::clamp(v - static_cast<float>(iy), 0.0f, 1.0f);
    const float a = solid_truth(w, ix, iy) ? 1.0f : 0.0f;
    const float b = solid_truth(w, ix + 1, iy) ? 1.0f : 0.0f;
    const float c = solid_truth(w, ix, iy + 1) ? 1.0f : 0.0f;
    const float d = solid_truth(w, ix + 1, iy + 1) ? 1.0f : 0.0f;
    return (a + (b - a) * fx) * (1.0f - fy) + (c + (d - c) * fx) * fy;
}
inline std::uint8_t material_at(const World &w, float lx, float ly)
{
    const int ix = static_cast<int>(std::floor(lx)), iy = static_cast<int>(std::floor(ly));
    const std::uint8_t m = w.cell(ix, iy);
    if (m != Air)
        return m;
    float best = 1e9f;
    std::uint8_t bm = Soil;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
        {
            const std::uint8_t cm = w.cell(ix + dx, iy + dy);
            if (cm == Air)
                continue;
            const float ddx = static_cast<float>(ix + dx) + 0.5f - lx;
            const float ddy = static_cast<float>(iy + dy) + 0.5f - ly;
            const float d = ddx * ddx + ddy * ddy;
            if (d < best)
            {
                best = d;
                bm = cm;
            }
        }
    return bm;
}

Rgb soil_hd(float lx, float ly, Theme theme)
{
    const float n1 = vnoise2(lx * 0.16f, ly * 0.16f, 151);
    const float n2 = vnoise(lx * 0.65f, ly * 0.65f, 153);
    if (theme == Theme::Desert)
    {
        const float dune = 0.5f + 0.5f * std::sin(ly * 0.95f + 1.7f * std::sin(lx * 0.15f + ly * 0.09f) + 1.8f * n1);
        Rgb c = mix(rgb(0xb3743c), rgb(0xe7b676), 0.35f + 0.45f * dune);
        const float ripple = std::sin(ly * 2.1f + 1.3f * std::sin(lx * 0.33f) + 2.0f * n2);
        c = mix(c, rgb(0xffe3ad), smooth(0.55f, 0.95f, ripple) * 0.22f);
        c = mix(c, rgb(0x8f5a2d), smooth(-0.6f, -0.95f, ripple) * 0.16f);
        c = add(c, Rgb{1.0f, 0.9f, 0.72f}, (n2 - 0.5f) * 0.07f);
        // sparse glinting sand grains
        c = mix(c, rgb(0xfff6d8), std::pow(vnoise(lx * 1.7f, ly * 1.7f, 157), 9.0f) * 0.8f);
        return c;
    }
    if (theme == Theme::Sea)
    {
        const float wave = 0.5f + 0.5f * std::sin(ly * 1.1f + 1.4f * std::sin(lx * 0.12f + ly * 0.07f) + 2.0f * n1);
        Rgb c = mix(rgb(0x9a7a68), rgb(0xd8b590), 0.35f + 0.45f * wave);
        c = mix(c, rgb(0xf0d8b8), smooth(0.58f, 0.95f, std::sin(ly * 2.3f + 1.1f * std::sin(lx * 0.3f))) * 0.22f);
        // coral specks
        const int cx = static_cast<int>(std::floor(lx / 4.0f)), cy = static_cast<int>(std::floor(ly / 3.6f));
        if (hash01(cx, cy, 231) > 0.6f)
        {
            const float px = cx * 4.0f + 1.0f + hash01(cx, cy, 232) * 2.0f;
            const float py = cy * 3.6f + 0.8f + hash01(cx, cy, 233) * 2.0f;
            const float d = std::sqrt((lx - px) * (lx - px) + (ly - py) * (ly - py));
            if (d < 1.1f)
            {
                const Rgb cc = hash01(cx, cy, 234) > 0.5f ? rgb(0xff8fae) : rgb(0x7fe0d0);
                c = mix(c, cc, (1.0f - smooth(0.3f, 1.1f, d)) * 0.55f);
            }
        }
        c = add(c, Rgb{0.85f, 0.95f, 1.0f}, (n2 - 0.5f) * 0.06f);
        return c;
    }
    if (theme == Theme::Mountain)
    {
        const float strata = 0.5f + 0.5f * std::sin(ly * 0.68f + 1.5f * std::sin(lx * 0.12f + ly * 0.07f) + 2.0f * n1);
        Rgb c = mix(rgb(0x4f4a48), rgb(0x8d8379), 0.3f + 0.45f * strata);
        c = mix(c, rgb(0xb3a99c), (0.25f + 0.35f * n2) * (0.35f + 0.65f * strata));
        c = mix(c, rgb(0x393535), smooth(0.86f, 0.98f, std::sin(ly * 1.15f + 2.0f * std::sin(lx * 0.17f) + 3.0f * n1)) * 0.25f);
        c = add(c, Rgb{1.0f, 0.95f, 0.9f}, (n2 - 0.5f) * 0.06f);
        return c;
    }
    if (theme == Theme::Jungle)
    {
        const float strata = 0.5f + 0.5f * std::sin(ly * 0.62f + 1.6f * std::sin(lx * 0.13f + ly * 0.08f) + 2.2f * n1);
        Rgb c = mix(rgb(0x5a2f1e), rgb(0xa5623a), 0.3f + 0.45f * strata);
        c = mix(c, rgb(0xc98452), (0.25f + 0.35f * n2) * (0.3f + 0.6f * strata));
        c = mix(c, rgb(0x2f6b3c), smooth(0.6f, 0.9f, vnoise2(lx * 0.25f, ly * 0.25f, 241)) * 0.22f);
        c = add(c, Rgb{1.0f, 0.85f, 0.65f}, (n2 - 0.5f) * 0.07f);
        return c;
    }
    const bool ochre = theme == Theme::Dirt;
    const float strata = 0.5f + 0.5f * std::sin(ly * 0.55f + 1.4f * std::sin(lx * 0.11f + ly * 0.06f) + 2.1f * n1);
    Rgb dark = ochre ? rgb(0x6e361d) : rgb(0x4f2d1e);
    Rgb mid = ochre ? rgb(0xa85c2f) : rgb(0x835034);
    Rgb light = ochre ? rgb(0xd88b4c) : rgb(0xb27a50);
    Rgb c = mix(dark, mid, 0.35f + 0.45f * n1);
    c = mix(c, light, (0.25f + 0.35f * n2) * (0.4f + 0.6f * strata));
    const float vein = std::sin(ly * 1.05f + 2.2f * std::sin(lx * 0.18f + ly * 0.11f) + 4.0f * n1);
    if (vein > 0.86f)
        c = mix(c, light, (1.0f - smooth(0.86f, 0.98f, vein)) * 0.20f);
    else if (vein < -0.9f)
        c = mix(c, dark, smooth(-0.9f, -0.99f, vein) * 0.28f);
    const float gx = lx / 5.5f, gy = ly / 4.5f;
    const int cx = static_cast<int>(std::floor(gx)), cy = static_cast<int>(std::floor(gy));
    if (hash01(cx, cy, ochre ? 331 : 161) > 0.52f)
    {
        const float px = cx * 5.5f + 1.2f + hash01(cx, cy, 162) * 3.1f;
        const float py = cy * 4.5f + 0.9f + hash01(cx, cy, 163) * 2.7f;
        const float r = 0.45f + hash01(cx, cy, 164) * 0.95f;
        const float d = std::sqrt((lx - px) * (lx - px) + (ly - py) * (ly - py));
        if (d < r + 0.5f)
        {
            const float t = 1.0f - smooth(r - 0.5f, r + 0.5f, d);
            const float lit = std::clamp(1.0f - (ly - py) / std::max(r, 0.3f) * 0.6f, 0.0f, 1.0f);
            c = mix(c, mix(dark, light, 0.35f + 0.5f * lit), t * 0.55f);
        }
    }
    c = add(c, {1.0f, 0.88f, 0.72f}, (n2 - 0.5f) * 0.06f);
    return c;
}

Rgb brick_hd(float lx, float ly, Theme theme)
{
    const float rowf = ly / 5.0f;
    const int row = static_cast<int>(std::floor(rowf));
    const float rv = rowf - static_cast<float>(row);
    const float shift = (row & 1) ? 5.0f : 0.0f;
    const float colf = (lx + shift) / 10.0f;
    const int col = static_cast<int>(std::floor(colf));
    const float cv = colf - static_cast<float>(col);
    const float dyT = rv * 5.0f, dyB = (1.0f - rv) * 5.0f;
    const float dxL = cv * 10.0f, dxR = (1.0f - cv) * 10.0f;
    const float dmin = std::min(std::min(dyT, dyB), std::min(dxL, dxR));
    const float h = hash01(col, row, 302 + static_cast<int>(theme));
    Rgb c, hi, shade, mortar, bottom;
    switch (theme)
    {
    case Theme::Ice:
        c = rgb(hash01(col, row, 301) > 0.5f ? 0x6fbde8 : 0x5eaedc);
        hi = rgb(0xffffff);
        shade = rgb(0x2f6fa4);
        mortar = rgb(0xe6fbff);
        bottom = rgb(0x2f6fa4);
        break;
    case Theme::Sea:
        c = mix(rgb(0x45b0a8), rgb(0x7adfd2), h);
        hi = rgb(0xe6fffb);
        shade = rgb(0x1a6f70);
        mortar = rgb(0xd4fbf2);
        bottom = rgb(0x1a6f70);
        break;
    case Theme::Desert:
        c = mix(rgb(0xbd8245), rgb(0xe3b06c), h);
        hi = rgb(0xfff0cd);
        shade = rgb(0x8a5427);
        mortar = rgb(0xf6e2b8);
        bottom = rgb(0x8a5427);
        break;
    case Theme::Mountain:
        c = mix(rgb(0x606b78), rgb(0x8d97a3), h);
        hi = rgb(0xf0f5fa);
        shade = rgb(0x3c4754);
        mortar = rgb(0xd9dee4);
        bottom = rgb(0x3c4754);
        break;
    case Theme::Jungle:
        c = mix(rgb(0x447052), rgb(0x6d9a77), h);
        hi = rgb(0xd9f0c8);
        shade = rgb(0x274b38);
        mortar = rgb(0xbfd9b4);
        bottom = rgb(0x274b38);
        break;
    default:
        c = mix(rgb(0xa53b3a), rgb(0xd6603f), h);
        hi = rgb(0xff9a70);
        shade = rgb(0x6e2428);
        mortar = rgb(0xe8c49a);
        bottom = rgb(0x6e2428);
        break;
    }
    c = mix(c, hi, 0.32f * smooth(2.4f, 0.2f, dyT));
    c = mix(c, bottom, 0.40f * smooth(3.0f, 4.9f, rv * 5.0f));
    c = mix(c, shade, 0.30f * smooth(1.6f, 0.1f, dxR));
    c = mix(c, mortar, 0.90f * (1.0f - smooth(0.22f, 0.46f, dmin)));
    c = add(c, {1.0f, 0.9f, 0.8f}, (vnoise(lx * 1.5f, ly * 1.5f, 311) - 0.5f) * 0.05f);
    return c;
}

Rgb grass_hd(const World &w, float lx, float ly, Theme theme)
{
    const int ix = static_cast<int>(std::floor(lx));
    int iy = static_cast<int>(std::floor(ly));
    while (iy > 0 && w.cell(ix, iy - 1) == Grass)
        --iy;
    const float depth = std::clamp((ly - static_cast<float>(iy)) / 3.0f, 0.0f, 1.0f);
    const float n = vnoise2(lx * 0.55f, ly * 0.9f, 172);
    std::uint32_t hi = 0xb7f460, mid = 0x69d555, low = 0x3a9648, tip = 0xd4ff88;
    if (theme == Theme::Desert)
    {
        hi = 0xd6ec74;
        mid = 0x93d65a;
        low = 0x509c40;
        tip = 0xf2ff9f;
    }
    else if (theme == Theme::Sea)
    {
        hi = 0x8ff7d8;
        mid = 0x3fd6aa;
        low = 0x1a8f78;
        tip = 0xc8fff0;
    }
    else if (theme == Theme::Mountain)
    {
        hi = 0xc9ea7c;
        mid = 0x7cc65c;
        low = 0x418e50;
        tip = 0xe6ff9f;
    }
    else if (theme == Theme::Jungle)
    {
        hi = 0xd2f766;
        mid = 0x6fdb4a;
        low = 0x2e9a3c;
        tip = 0xe8ff93;
    }
    Rgb c = mix(rgb(hi), rgb(mid), smooth(0.0f, 0.55f, depth));
    c = mix(c, rgb(low), smooth(0.5f, 1.0f, depth));
    c = mix(c, rgb(hi), n * 0.30f * (1.0f - depth * 0.5f));
    const float blade = vnoise(lx * 2.3f, ly * 0.5f, 173);
    c = mix(c, rgb(tip), smooth(0.68f, 0.86f, blade) * 0.35f * (1.0f - depth));
    return c;
}

Rgb snow_hd(float lx, float ly, Theme theme)
{
    const float n = vnoise2(lx * 0.45f, ly * 0.6f, 181);
    Rgb cool = rgb(0xc9edfc), white = rgb(0xf4fdff), dark = rgb(0x9ad7f0), spark = rgb(0xffffff);
    if (theme == Theme::Sea)
    {
        cool = rgb(0xb6f2ec);
        white = rgb(0xf0fffd);
        dark = rgb(0x7fd8d0);
    }
    else if (theme == Theme::Desert)
    {
        cool = rgb(0xe6c48f);
        white = rgb(0xfff2d8);
        dark = rgb(0xc99a63);
    }
    else if (theme == Theme::Mountain)
    {
        cool = rgb(0xd3eefc);
        white = rgb(0xffffff);
        dark = rgb(0xa8cde6);
    }
    Rgb c = mix(cool, white, n);
    c = mix(c, dark, smooth(0.55f, 0.85f, vnoise2(lx * 0.3f, ly * 0.35f, 182)) * 0.25f);
    c = mix(c, spark, 0.55f * std::pow(vnoise(lx * 1.9f, ly * 1.9f, 183), 7.0f));
    return c;
}
Rgb ice_hd(float lx, float ly, Theme theme)
{
    const float strata = 0.5f + 0.5f * std::sin(ly * 0.42f + lx * 0.10f + 1.5f * std::sin(lx * 0.05f + ly * 0.08f));
    const float n = vnoise2(lx * 0.28f, ly * 0.28f, 191);
    Rgb a = rgb(0x5aa6d2), b = rgb(0xa9e3fa), dk = rgb(0x2f6e9e), lite = rgb(0xe9fbff);
    if (theme == Theme::Sea)
    {
        a = rgb(0x2ea7b8);
        b = rgb(0x9fecf0);
        dk = rgb(0x176f80);
        lite = rgb(0xe6ffff);
    }
    else if (theme == Theme::Mountain)
    {
        a = rgb(0x7ab5df);
        b = rgb(0xd6f2ff);
        dk = rgb(0x407aa8);
        lite = rgb(0xf6feff);
    }
    else if (theme == Theme::Desert)
    {
        a = rgb(0xc99a63);
        b = rgb(0xf0d3a6);
        dk = rgb(0x8a5c34);
        lite = rgb(0xfff2d8);
    }
    Rgb c = mix(a, b, 0.35f + 0.35f * strata + 0.30f * n);
    const float iv = std::abs(vnoise2(lx * 0.23f, ly * 0.23f, 195) - 0.5f);
    if (iv < 0.014f)
        c = mix(c, lite, (1.0f - iv / 0.014f) * 0.55f);
    else
    {
        const float iv2 = std::abs(vnoise2(lx * 0.17f + 5.0f, ly * 0.17f - 3.0f, 197) - 0.5f);
        if (iv2 < 0.012f)
            c = mix(c, dk, (1.0f - iv2 / 0.012f) * 0.32f);
    }
    const float g = std::pow(vnoise(lx * 1.3f, ly * 1.3f, 193), 11.0f);
    c = mix(c, rgb(0xffffff), g * 0.9f);
    return c;
}

Rgb rock_hd(Theme theme, float lx, float ly)
{
    const float n = vnoise2(lx * 0.22f, ly * 0.22f, 61);
    const float n2 = vnoise(lx * 0.9f, ly * 0.9f, 63);
    if (theme == Theme::Sunset)
    {
        const float rowf = ly / 13.0f;
        const int row = static_cast<int>(std::floor(rowf));
        const float rv = rowf - static_cast<float>(row);
        const float colf = (lx + ((row & 1) ? 9.0f : 0.0f) + 2.4f * std::sin(ly * 0.06f)) / 18.0f;
        const int col = static_cast<int>(std::floor(colf));
        const float cv = colf - static_cast<float>(col);
        const float h = hash01(col, row, 65);
        Rgb c = mix(rgb(0x252d52), rgb(0x4c5888), 0.40f + 0.35f * n + 0.25f * h);
        const float dyT = rv * 13.0f, dxL = cv * 18.0f;
        const float seam = 1.0f - smooth(0.2f, 0.7f, std::min(dyT, std::min((1.0f - rv) * 13.0f, std::min(dxL, (1.0f - cv) * 18.0f))));
        c = mix(c, rgb(0x12142c), seam * 0.55f);
        c = mix(c, rgb(0x7c8ac4), (1.0f - smooth(0.4f, 2.0f, dyT)) * 0.25f);
        const float vein = std::abs(vnoise2(lx * 0.20f, ly * 0.20f, 67) - 0.5f);
        if (vein < 0.018f)
            c = mix(c, rgb(0x13152e), (1.0f - vein / 0.018f) * 0.30f);
        return c;
    }
    if (theme == Theme::Ice)
    {
        const float layer = 0.5f + 0.5f * std::sin(ly * 0.35f + 2.2f * std::sin(lx * 0.05f) + 1.5f * n);
        Rgb c = mix(rgb(0x20365f), rgb(0x486da3), 0.35f + 0.40f * layer + 0.25f * n);
        const float vein = std::abs(vnoise2(lx * 0.22f, ly * 0.22f, 77) - 0.5f);
        if (vein < 0.016f)
            c = mix(c, rgb(0x9cc9ee), (1.0f - vein / 0.016f) * 0.32f);
        c = mix(c, rgb(0xb6dcf7), smooth(0.58f, 0.82f, n2) * 0.22f);
        return c;
    }
    if (theme == Theme::Dirt)
    {
        const float layer = 0.5f + 0.5f * std::sin(ly * 0.36f + 2.4f * std::sin(lx * 0.06f + ly * 0.04f) + 2.0f * n);
        Rgb c = mix(rgb(0x23141a), rgb(0x4d2c23), 0.35f + 0.38f * layer + 0.27f * n);
        c = mix(c, rgb(0x73452f), smooth(0.30f, 0.02f, std::abs(layer - 0.72f)) * 0.30f);
        const float vein = std::abs(vnoise2(lx * 0.19f, ly * 0.19f, 78) - 0.5f);
        if (vein < 0.016f)
            c = mix(c, rgb(0x8c5c3a), (1.0f - vein / 0.016f) * 0.34f);
        return c;
    }
    if (theme == Theme::Desert)
    {
        // Stratified sandstone cliff
        const float band = std::sin(ly * 0.22f + 2.0f * std::sin(lx * 0.035f + ly * 0.02f) + 1.8f * n);
        Rgb c = mix(rgb(0x7a3f24), rgb(0xc97a45), 0.40f + 0.32f * band + 0.28f * n);
        const float rim = std::sin(ly * 0.62f + 2.0f * std::sin(lx * 0.05f) + 1.2f * n);
        c = mix(c, rgb(0xe3a05f), smooth(0.7f, 0.98f, rim) * 0.35f);
        c = mix(c, rgb(0x5a2a1a), smooth(-0.82f, -0.98f, rim) * 0.30f);
        const float vein = std::abs(vnoise2(lx * 0.16f, ly * 0.24f, 471) - 0.5f);
        if (vein < 0.015f)
            c = mix(c, rgb(0x4a2114), (1.0f - vein / 0.015f) * 0.35f);
        return c;
    }
    if (theme == Theme::Sea)
    {
        const float bumps = vnoise2(lx * 0.35f, ly * 0.3f, 481);
        Rgb c = mix(rgb(0x0f3248), rgb(0x1e5a6e), 0.35f + 0.4f * bumps + 0.2f * n2);
        // coral crusts
        if (hash01(static_cast<int>(lx / 5.0f), static_cast<int>(ly / 5.0f), 483) > 0.82f)
            c = mix(c, rgb(0x2f7a86), smooth(0.55f, 0.85f, bumps) * 0.45f);
        const float vein = std::abs(vnoise2(lx * 0.2f, ly * 0.2f, 485) - 0.5f);
        if (vein < 0.015f)
            c = mix(c, rgb(0x07202f), (1.0f - vein / 0.015f) * 0.4f);
        return c;
    }
    if (theme == Theme::Mountain)
    {
        // Grey granite strata
        const float layer = 0.5f + 0.5f * std::sin(ly * 0.8f + 2.2f * std::sin(lx * 0.06f + ly * 0.04f) + 2.4f * n);
        Rgb c = mix(rgb(0x3c444e), rgb(0x727d89), 0.35f + 0.38f * layer + 0.27f * n);
        c = mix(c, rgb(0xa8b4bf), smooth(0.80f, 0.98f, layer) * 0.28f);
        const float vein = std::abs(vnoise2(lx * 0.2f, ly * 0.24f, 491) - 0.5f);
        if (vein < 0.014f)
            c = mix(c, rgb(0x1e252e), (1.0f - vein / 0.014f) * 0.42f);
        const float frost = smooth(0.62f, 0.86f, vnoise2(lx * 0.35f, ly * 0.4f, 493));
        c = mix(c, rgb(0xe8f4fc), frost * 0.22f);
        return c;
    }
    if (theme == Theme::Jungle)
    {
        const float bumps = vnoise2(lx * 0.28f, ly * 0.28f, 501);
        Rgb c = mix(rgb(0x1b2b24), rgb(0x3c5a44), 0.35f + 0.42f * bumps + 0.2f * n2);
        const float moss = smooth(0.55f, 0.82f, vnoise2(lx * 0.42f, ly * 0.42f, 503));
        c = mix(c, rgb(0x4f8a45), moss * 0.35f);
        const float vein = std::abs(vnoise2(lx * 0.2f, ly * 0.2f, 505) - 0.5f);
        if (vein < 0.015f)
            c = mix(c, rgb(0x0c1712), (1.0f - vein / 0.015f) * 0.4f);
        return c;
    }
    // Brick castle frame: dark crimson stone masonry
    const float rowf = ly / 6.0f;
    const int row = static_cast<int>(std::floor(rowf));
    const float rv = rowf - static_cast<float>(row);
    const float colf = (lx + ((row & 1) ? 6.0f : 0.0f)) / 12.0f;
    const int col = static_cast<int>(std::floor(colf));
    const float cv = colf - static_cast<float>(col);
    const float dyT = rv * 6.0f, dxL = cv * 12.0f;
    const float seam = 1.0f - smooth(0.25f, 0.7f, std::min(dyT, std::min((1.0f - rv) * 6.0f, std::min(dxL, (1.0f - cv) * 12.0f))));
    Rgb c = mix(rgb(0x3f1a25), rgb(0x6d3038), hash01(col, row, 471) * 0.7f + 0.3f * n);
    c = mix(c, rgb(0x2a121c), seam * 0.65f);
    c = mix(c, rgb(0xa55858), (1.0f - smooth(0.4f, 1.8f, dyT)) * 0.28f);
    return c;
}

Rgb terrain_hd_color(const World &w, Theme theme, float lx, float ly, std::uint8_t mat, float nx, float ny, float edge)
{
    Rgb c;
    std::uint32_t rim = 0xffffff, shade = 0x000000;
    float rim_strength = 0.0f, shade_strength = 0.0f;
    auto pick = [&](std::uint32_t r, float rs, std::uint32_t sh, float ss) {
        rim = r;
        rim_strength = rs;
        shade = sh;
        shade_strength = ss;
    };
    switch (mat)
    {
    case Brick:
        c = brick_hd(lx, ly, theme);
        if (theme == Theme::Ice)
            pick(0xf4fdff, 0.45f, 0x1c436c, 0.55f);
        else if (theme == Theme::Sea)
            pick(0xe6fffb, 0.45f, 0x145a60, 0.55f);
        else if (theme == Theme::Desert)
            pick(0xfff0cd, 0.45f, 0x7a4a22, 0.55f);
        else if (theme == Theme::Mountain)
            pick(0xf4f8fc, 0.45f, 0x2c3742, 0.55f);
        else if (theme == Theme::Jungle)
            pick(0xe2f5d2, 0.45f, 0x1d3b2a, 0.55f);
        else
            pick(0xffc19a, 0.45f, 0x2a101a, 0.55f);
        break;
    case Snow:
        c = snow_hd(lx, ly, theme);
        if (theme == Theme::Sea)
            pick(0xffffff, 0.70f, 0x2f7f8f, 0.62f);
        else if (theme == Theme::Desert)
            pick(0xfff6e0, 0.60f, 0x8a5f38, 0.62f);
        else
            pick(0xffffff, 0.70f, theme == Theme::Mountain ? 0x5a8ab0 : 0x4a86b4, 0.65f);
        break;
    case Ice:
        c = ice_hd(lx, ly, theme);
        if (theme == Theme::Sea)
            pick(0xf0ffff, 0.55f, 0x0f5666, 0.62f);
        else if (theme == Theme::Mountain)
            pick(0xf6feff, 0.60f, 0x35658f, 0.62f);
        else
            pick(0xf2fdff, 0.60f, 0x1c446e, 0.65f);
        break;
    case Grass:
        c = grass_hd(w, lx, ly, theme);
        if (theme == Theme::Sea)
            pick(0xd4fff4, 0.55f, 0x0c4a44, 0.60f);
        else if (theme == Theme::Desert)
            pick(0xf4ffa8, 0.55f, 0x2f5a22, 0.58f);
        else if (theme == Theme::Jungle)
            pick(0xe8ff9a, 0.55f, 0x123f22, 0.60f);
        else
            pick(0xd7ff8a, 0.55f, 0x18351f, 0.60f);
        break;
    case Soil:
        c = soil_hd(lx, ly, theme);
        if (theme == Theme::Sea)
            pick(0xf6e2c8, 0.40f, 0x2a1d18, 0.60f);
        else if (theme == Theme::Desert)
            pick(0xffe9b8, 0.42f, 0x3a1c0e, 0.58f);
        else if (theme == Theme::Mountain)
            pick(0xcfc6ba, 0.40f, 0x1d1a18, 0.60f);
        else if (theme == Theme::Jungle)
            pick(0xe3a878, 0.40f, 0x22120c, 0.60f);
        else
            pick(theme == Theme::Dirt ? 0xf0c08a : 0xe0b07c, 0.40f, 0x1b1120, 0.60f);
        break;
    default: // Rock
        c = rock_hd(theme, lx, ly);
        if (theme == Theme::Sunset)
            pick(0x9db3ff, 0.30f, 0x120f24, 0.55f);
        else if (theme == Theme::Ice)
            pick(0xa9d6f7, 0.50f, 0x0a1228, 0.60f);
        else if (theme == Theme::Dirt)
            pick(0x8a5c3e, 0.35f, 0x100a13, 0.60f);
        else if (theme == Theme::Brick)
            pick(0xd09472, 0.35f, 0x110810, 0.65f);
        else if (theme == Theme::Desert)
            pick(0xffc98a, 0.45f, 0x2a120a, 0.60f);
        else if (theme == Theme::Sea)
            pick(0x6fd0cf, 0.40f, 0x041824, 0.60f);
        else if (theme == Theme::Mountain)
            pick(0xe8f4fc, 0.50f, 0x141b24, 0.62f);
        else
            pick(0x9fce7e, 0.35f, 0x08130d, 0.62f);
        break;
    }
    if (edge > 0.05f && (mat == Rock || mat == Soil))
    {
        float t = smooth(0.48f, 0.74f, vnoise2(lx * 0.33f, ly * 0.33f, 555)) * edge;
        if (theme == Theme::Sunset || theme == Theme::Dirt)
            c = mix(c, rgb(0x3a7d59), t * 0.40f * (mat == Rock ? 1.0f : 0.55f));
        else if (theme == Theme::Jungle)
            c = mix(c, rgb(0x4f9a4a), t * 0.55f * (mat == Rock ? 1.0f : 0.5f));
        else if (theme == Theme::Sea)
            c = mix(c, rgb(0x2f8a86), t * 0.45f * (mat == Rock ? 1.0f : 0.45f));
        else if (theme == Theme::Ice)
            c = mix(c, rgb(0xc6e7fb), t * 0.55f);
        else if (theme == Theme::Mountain)
            c = mix(c, rgb(0xf0f8ff), t * 0.55f);
        else if (theme == Theme::Desert)
            c = mix(c, rgb(0xe8b06e), t * 0.35f * (mat == Rock ? 1.0f : 0.5f));
        else if (theme == Theme::Brick)
            c = mix(c, rgb(0x3f7a52), t * 0.32f);
    }
    if (edge > 0.01f)
    {
        if (ny < -0.30f)
            c = mix(c, rgb(rim), edge * rim_strength * (-ny));
        else if (ny > 0.30f)
            c = mix(c, rgb(shade), edge * shade_strength * ny);
        else
            c = mix(c, rgb(shade), edge * 0.38f * std::abs(nx));
    }
    return c;
}

void paint_terrain_pixel(const World &w, Theme theme, int tx, int ty, std::uint8_t *dst)
{
    const float lx = (tx + 0.5f) / kTexScale;
    const float ly = (ty + 0.5f) / kTexScale;
    const float f = solid_field(w, lx, ly);
    if (f <= 0.02f)
    {
        dst[0] = dst[1] = dst[2] = dst[3] = 0;
        return;
    }
    const float alpha = smooth(0.26f, 0.72f, f);
    if (alpha <= 0.01f)
    {
        dst[0] = dst[1] = dst[2] = dst[3] = 0;
        return;
    }
    const std::uint8_t mat = material_at(w, lx, ly);
    const float step = 0.42f;
    const float gx = solid_field(w, lx + step, ly) - solid_field(w, lx - step, ly);
    const float gy = solid_field(w, lx, ly + step) - solid_field(w, lx, ly - step);
    float nx = -gx, ny = -gy;
    const float len = std::sqrt(nx * nx + ny * ny);
    if (len > 1e-4f)
    {
        nx /= len;
        ny /= len;
    }
    const float edge = 1.0f - smooth(0.58f, 0.93f, f);
    Rgb c = terrain_hd_color(w, theme, lx, ly, mat, nx, ny, edge);
    dst[0] = static_cast<std::uint8_t>(std::clamp(c.r, 0.0f, 1.0f) * 255.0f + 0.5f);
    dst[1] = static_cast<std::uint8_t>(std::clamp(c.g, 0.0f, 1.0f) * 255.0f + 0.5f);
    dst[2] = static_cast<std::uint8_t>(std::clamp(c.b, 0.0f, 1.0f) * 255.0f + 0.5f);
    dst[3] = static_cast<std::uint8_t>(alpha * 255.0f + 0.5f);
}

void fill_rect(World &w, int x0, int y0, int x1, int y1, std::uint8_t body, std::uint8_t top = Air, int top_rows = 0)
{
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            w.set_cell(x, y, (top != Air && top != body && y < y0 + top_rows) ? top : body);
}
} // namespace

std::uint8_t theme_body_material(Theme theme)
{
    switch (theme)
    {
    case Theme::Ice:
        return Ice;
    case Theme::Brick:
        return Brick;
    default:
        return Soil;
    }
}
std::uint8_t theme_top_material(Theme theme)
{
    switch (theme)
    {
    case Theme::Ice:
    case Theme::Mountain:
        return Snow;
    case Theme::Brick:
        return Brick;
    default:
        return Grass;
    }
}

void build_world(World &w, const LevelDef &d)
{
    const Theme theme = d.theme;
    if (d.layout == 8)
    {
        w.rgba.assign(static_cast<std::size_t>(kTexW) * kTexH * 4, 0);
        paint_terrain_rect(w, 0, 0, kWorldW, kWorldH, theme);
        return;
    }
    w.cells.assign(static_cast<std::size_t>(kWorldW) * kWorldH, Air);
    const std::uint8_t body = theme_body_material(theme);
    const std::uint8_t top = theme_top_material(theme);
    switch (d.layout)
    {
    case 0: // Fun 01 - Just dig! (sunset arch)
        fill_rect(w, 0, 0, 95, kWorldH, Rock);
        fill_rect(w, 560, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 95, 140, 560, 190, Soil, Grass, 3);
        fill_rect(w, 95, 250, 560, kWorldH, Soil, Grass, 3);
        break;
    case 1: // Ice cavern
        fill_rect(w, 0, 0, kWorldW, 20, Rock);
        fill_rect(w, 0, 0, 48, kWorldH, Rock);
        fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 48, 130, 430, 170, Ice, Snow, 3);
        fill_rect(w, 430, 20, 470, 170, Rock);
        fill_rect(w, 48, 250, 592, kWorldH, Ice, Snow, 3);
        break;
    case 2: // Leafy cave
        fill_rect(w, 0, 0, kWorldW, 18, Rock);
        fill_rect(w, 0, 0, 48, kWorldH, Rock);
        fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 48, 140, 445, 178, Soil, Grass, 3);
        fill_rect(w, 352, 62, 384, 140, Soil, Grass, 3);
        fill_rect(w, 48, 250, 592, kWorldH, Soil, Grass, 3);
        break;
    case 3: // Brick castle
        fill_rect(w, 0, 0, 48, kWorldH, Rock);
        fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 48, 150, 430, 190, Brick);
        fill_rect(w, 430, 40, 470, 190, Brick);
        fill_rect(w, 48, 250, 592, kWorldH, Brick);
        break;
    case 4: // Generic dig arch: p0=top_y p1=thickness p2=pillar_x
    {
        const int top_y = static_cast<int>(d.p[0]);
        const int thick = static_cast<int>(d.p[1]);
        const int pillar_x = static_cast<int>(d.p[2]);
        const int floor_y = static_cast<int>(d.floor_y);
        fill_rect(w, 0, 0, 48, kWorldH, Rock);
        fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 48, top_y, pillar_x, top_y + thick, body, top, 3);
        fill_rect(w, pillar_x, 0, pillar_x + 34, top_y + thick, Rock);
        fill_rect(w, 48, floor_y, 592, kWorldH, body, top, 3);
        break;
    }
    case 5: // Multi-wall bash (+ optional lava pit): p0=ledge_y p1=thick p2=ledge_end
            // p3=wall1_x p4=wall_top p5=wall_gap p6=wall_count p7=pit_x0 p8=pit_x1
    {
        const int ledge_y = static_cast<int>(d.p[0]);
        const int thick = static_cast<int>(d.p[1]);
        const int ledge_end = static_cast<int>(d.p[2]);
        const int wall1 = static_cast<int>(d.p[3]);
        const int wall_top = static_cast<int>(d.p[4]);
        const int gap = static_cast<int>(d.p[5]);
        const int count = std::max(1, static_cast<int>(d.p[6]));
        const int pit0 = static_cast<int>(d.p[7]);
        const int pit1 = static_cast<int>(d.p[8]);
        const int floor_y = static_cast<int>(d.floor_y);
        fill_rect(w, 0, 0, 48, kWorldH, Rock);
        fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 48, ledge_y, ledge_end, ledge_y + thick, body, top, 3);
        for (int i = 0; i < count; ++i)
        {
            const int wx = wall1 + i * (32 + gap);
            fill_rect(w, wx, wall_top, wx + 32, ledge_y, body, top, 3);
        }
        if (pit1 > pit0)
        {
            fill_rect(w, 48, floor_y, pit0, kWorldH, body, top, 3);
            fill_rect(w, pit1, floor_y, 592, kWorldH, body, top, 3);
        }
        else
        {
            fill_rect(w, 48, floor_y, 592, kWorldH, body, top, 3);
        }
        break;
    }
    case 6: // Double dig (+ optional lava pit): p0=top_y p1=top_thick p2=pillar1_x
            // p3=mid_y p4=mid_thick p5=pillar2_x p6=pit_x0 p7=pit_x1
    {
        const int top_y = static_cast<int>(d.p[0]);
        const int top_thick = static_cast<int>(d.p[1]);
        const int pillar1_x = static_cast<int>(d.p[2]);
        const int mid_y = static_cast<int>(d.p[3]);
        const int mid_thick = static_cast<int>(d.p[4]);
        const int pillar2_x = static_cast<int>(d.p[5]);
        const int pit0 = static_cast<int>(d.p[6]);
        const int pit1 = static_cast<int>(d.p[7]);
        const int floor_y = static_cast<int>(d.floor_y);
        fill_rect(w, 0, 0, 48, kWorldH, Rock);
        fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 48, top_y, pillar1_x, top_y + top_thick, body, top, 3);
        fill_rect(w, pillar1_x, 0, pillar1_x + 34, top_y + top_thick, Rock);
        fill_rect(w, 48, mid_y, pillar2_x, mid_y + mid_thick, body, top, 3);
        fill_rect(w, pillar2_x, std::max(0, mid_y - 58), pillar2_x + 34, mid_y + mid_thick, Rock);
        if (pit1 > pit0)
        {
            fill_rect(w, 48, floor_y, pit0, kWorldH, body, top, 3);
            fill_rect(w, pit1, floor_y, 592, kWorldH, body, top, 3);
        }
        else
        {
            fill_rect(w, 48, floor_y, 592, kWorldH, body, top, 3);
        }
        break;
    }
    case 9: // Dig chimney: rock shelf with a single diggable window
            // p0=top_y p1=thick p2=pillar_x p3=chim_x p4=chim_w
    {
        const int top_y = static_cast<int>(d.p[0]);
        const int thick = static_cast<int>(d.p[1]);
        const int pillar_x = static_cast<int>(d.p[2]);
        const int chim_x = static_cast<int>(d.p[3]);
        const int chim_w = static_cast<int>(d.p[4]);
        const int floor_y = static_cast<int>(d.floor_y);
        fill_rect(w, 0, 0, 48, kWorldH, Rock);
        fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 48, top_y, pillar_x, top_y + thick, Rock);
        fill_rect(w, chim_x, top_y, chim_x + chim_w, top_y + thick, body, top, 3);
        fill_rect(w, pillar_x, 0, pillar_x + 34, top_y + thick, Rock);
        fill_rect(w, 48, floor_y, 592, kWorldH, body, top, 3);
        break;
    }
    case 7: // Generic floater drop: p0=platform_y p1=thickness p2=platform_end
    {
        const int platform_y = static_cast<int>(d.p[0]);
        const int thick = static_cast<int>(d.p[1]);
        const int platform_end = static_cast<int>(d.p[2]);
        const int floor_y = static_cast<int>(d.floor_y);
        fill_rect(w, 0, 0, 48, kWorldH, Rock);
        fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
        fill_rect(w, 48, platform_y, platform_end, platform_y + thick, body, top, 3);
        fill_rect(w, 48, floor_y, 592, kWorldH, body, top, 3);
        break;
    }
    default:
        break;
    }
    w.rgba.assign(static_cast<std::size_t>(kTexW) * kTexH * 4, 0);
    paint_terrain_rect(w, 0, 0, kWorldW, kWorldH, theme);
}

void build_editor_template(World &w, Theme theme)
{
    w.cells.assign(static_cast<std::size_t>(kWorldW) * kWorldH, Air);
    const std::uint8_t body = theme_body_material(theme);
    const std::uint8_t top = theme_top_material(theme);
    fill_rect(w, 0, 0, 48, kWorldH, Rock);
    fill_rect(w, 592, 0, kWorldW, kWorldH, Rock);
    fill_rect(w, 48, 260, 592, kWorldH, body, top, 3);
    w.rgba.assign(static_cast<std::size_t>(kTexW) * kTexH * 4, 0);
    paint_terrain_rect(w, 0, 0, kWorldW, kWorldH, theme);
}

void paint_background(std::vector<std::uint8_t> &out, Theme theme)
{
    out.assign(static_cast<std::size_t>(kTexW) * kTexH * 4, 0);
    switch (theme)
    {
    case Theme::Sunset:
        paint_sunset(out);
        break;
    case Theme::Ice:
        paint_ice(out);
        break;
    case Theme::Dirt:
        paint_dirt(out);
        break;
    case Theme::Brick:
        paint_brick(out);
        break;
    case Theme::Desert:
        paint_desert(out);
        break;
    case Theme::Sea:
        paint_sea(out);
        break;
    case Theme::Mountain:
        paint_mountain(out);
        break;
    case Theme::Jungle:
        paint_jungle(out);
        break;
    }
}

void paint_terrain_rect(World &world, int x0, int y0, int x1, int y1, Theme theme)
{
    x0 = std::clamp(x0, 0, kWorldW);
    y0 = std::clamp(y0, 0, kWorldH);
    x1 = std::clamp(x1, 0, kWorldW);
    y1 = std::clamp(y1, 0, kWorldH);
    const int px0 = x0 * kTexScale, py0 = y0 * kTexScale;
    const int px1 = x1 * kTexScale, py1 = y1 * kTexScale;
    for (int ty = py0; ty < py1; ++ty)
    {
        for (int tx = px0; tx < px1; ++tx)
        {
            const std::size_t i = (static_cast<std::size_t>(ty) * kTexW + static_cast<std::size_t>(tx)) * 4;
            paint_terrain_pixel(world, theme, tx, ty, &world.rgba[i]);
        }
    }
}
} // namespace lemmings
