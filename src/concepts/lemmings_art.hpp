// Lemmings PS5 - HD procedural backdrops and terrain (mask 640x300, textures 1920x900).
#pragma once

#include <cstdint>
#include <vector>

namespace lemmings
{
constexpr int kWorldW = 640;
constexpr int kWorldH = 300;
constexpr int kTexScale = 3;
constexpr int kTexW = kWorldW * kTexScale;
constexpr int kTexH = kWorldH * kTexScale;

enum Material : std::uint8_t
{
    Air = 0,
    Soil = 1,
    Rock = 2,
    Grass = 3,
    Brick = 4,
    Ice = 5,
    Snow = 6,
};

enum class Theme : std::uint8_t
{
    Sunset = 0,
    Ice = 1,
    Dirt = 2,
    Brick = 3,
    Desert = 4,
    Sea = 5,
    Mountain = 6,
    Jungle = 7,
};
constexpr int kThemeCount = 8;
struct LevelDef;

inline bool is_diggable(std::uint8_t m)
{
    return m == Soil || m == Grass || m == Brick || m == Ice || m == Snow;
}

struct World
{
    std::vector<std::uint8_t> cells; // kWorldW * kWorldH physics/collision grid
    std::vector<std::uint8_t> rgba;  // kTexW * kTexH * 4 HD texture, row-major from the top

    std::uint8_t cell(int x, int y) const
    {
        if (x < 0 || x >= kWorldW || y < 0 || y >= kWorldH)
            return Air;
        return cells[static_cast<std::size_t>(y) * kWorldW + static_cast<std::size_t>(x)];
    }
    void set_cell(int x, int y, std::uint8_t value)
    {
        if (x < 0 || x >= kWorldW || y < 0 || y >= kWorldH)
            return;
        cells[static_cast<std::size_t>(y) * kWorldW + static_cast<std::size_t>(x)] = value;
    }
};

// Builds the terrain mask and HD texture of a built-in or custom level.
void build_world(World &world, const LevelDef &level);
// Material helpers for the level editor.
std::uint8_t theme_body_material(Theme theme);
std::uint8_t theme_top_material(Theme theme);
void build_editor_template(World &world, Theme theme);

// Paints the HD backdrop (kTexW * kTexH * 4) for a theme.
void paint_background(std::vector<std::uint8_t> &rgba, Theme theme);

// Recomputes the HD terrain pixels covering the logical cell rectangle [x0, x1) x [y0, y1).
void paint_terrain_rect(World &world, int x0, int y0, int x1, int y1, Theme theme);
} // namespace lemmings
