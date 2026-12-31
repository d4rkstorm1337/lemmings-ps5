// Lemmings PS5 - four themed tables inspired by the Amiga Lemmings (original art and levels).
#include "concepts/concepts.hpp"
#include "concepts/lemmings_art.hpp"
#include "concepts/lemmings_levels.hpp"
#include "core/save_file.hpp"
#include "core/tween.hpp"
#include "ui/glyphs.hpp"

#include <GL/glcorearb.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace hui::concepts
{
namespace
{
bool g_quit_requested = false;
using gfx::Color;
using gfx::DrawList;
using gfx::Rect;

constexpr float kScale = 3.0f;
constexpr float kWorldTop = 90.0f;
constexpr float kPlayH = 900.0f;
constexpr float kWorldW = static_cast<float>(lemmings::kWorldW);
constexpr float kWorldH = static_cast<float>(lemmings::kWorldH);

inline float vx(float lx) { return lx * kScale; }
inline float vy(float ly) { return kWorldTop + ly * kScale; }
inline Color col(std::uint32_t hex, float a = 1.0f) { return Color::rgb(hex, a); }

constexpr float kWalkSpeed = 32.0f;
constexpr float kGravity = 520.0f;
constexpr float kMaxFall = 250.0f;
constexpr float kSplatDistance = 130.0f;
constexpr float kDigSpeed = 16.0f;
constexpr float kDigRadius = 6.8f;
constexpr float kCursorSpeed = 340.0f;
constexpr float kPadCursorSpeed = 260.0f;
constexpr float kAssignRadius = 30.0f;
constexpr float kStep = 1.0f / 120.0f;
constexpr float kPi = 3.14159265358979f;
constexpr int kBuiltinCount = lemmings::kBuiltinLevelCount;
constexpr int kCustomIndex = kBuiltinCount;
constexpr int kSkillCount = 8;

enum class Skill : std::uint8_t
{
    climber = 0,
    floater = 1,
    bomber = 2,
    blocker = 3,
    builder = 4,
    basher = 5,
    miner = 6,
    digger = 7,
    count,
};
constexpr const char *kSkillNamesFr[kSkillCount] = {
    "GRIMPEUR", "FLOTTEUR", "KAMIKAZE", "BLOQUEUR", "BATISSEUR", "CASSEUR", "MINEUR", "CREUSEUR",
};
constexpr const char *kSkillNamesEn[kSkillCount] = {
    "CLIMBER", "FLOATER", "BOMBER", "BLOCKER", "BUILDER", "BASHER", "MINER", "DIGGER",
};
constexpr const char *kThemeNamesFr[lemmings::kThemeCount] = {
    "SUNSET", "GLACE", "TERRE", "BRIQUE", "DESERT", "MER", "MONTAGNE", "JUNGLE",
};
constexpr const char *kThemeNamesEn[lemmings::kThemeCount] = {
    "SUNSET", "ICE", "EARTH", "BRICK", "DESERT", "SEA", "MOUNTAIN", "JUNGLE",
};
constexpr const char *kLangPath = "/download0/lemmings-ps5/lang.txt";
inline std::uint32_t theme_accent(lemmings::Theme t)
{
    static constexpr std::uint32_t kAccent[lemmings::kThemeCount] = {
        0xffc857, 0x8fdcff, 0xb9f06a, 0xff9a6b, 0xffc56b, 0x5eead4, 0xbfe4ff, 0xb9f06a,
    };
    return kAccent[static_cast<int>(t) % lemmings::kThemeCount];
}

struct CustomLevel
{
    bool valid = false;
    lemmings::Theme theme = lemmings::Theme::Sunset;
    int required = 1;
    int total = 10;
    float spawn_x = 180.0f;
    float spawn_y = 208.0f;
    float exit_x = 520.0f;
    float floor_y = 260.0f;
    std::vector<std::uint8_t> cells;
};
constexpr const char *kCustomLevelPath = "/download0/lemmings-ps5/custom.level";

struct Lemming
{
    enum State : std::uint8_t
    {
        walking,
        falling,
        digging,
        blocker,
        building,
        bashing,
        mining,
        climbing,
    };
    float x = 0.0f;
    float y = 0.0f;
    float vy = 0.0f;
    float fall_start = 0.0f;
    float anim = 0.0f;
    float phase = 0.0f;
    int dir = 1;
    State state = walking;
    bool removed = false;
    bool saved = false;
    bool climber = false;
    bool floater = false;
    float bomb_timer = 0.0f;
    int build_left = 0;
    float build_clock = 0.0f;
};

enum class PKind : std::uint8_t
{
    dirt,
    sparkle,
    dust,
    confetti,
    heart,
};

struct Particle
{
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 1.0f;
    float max_life = 1.0f;
    float size = 1.0f;
    float rot = 0.0f;
    float spin = 0.0f;
    float gravity = 0.0f;
    Color color{};
    PKind kind = PKind::dirt;
};

enum class Modal : std::uint8_t
{
    none,
    pause_menu,
    won,
    lost,
};

struct Flower
{
    float x;
    float base_y;
    std::uint32_t hex;
    float sway;
    int kind; // 0 flower, 1 alpine pine, 2 cactus, 3 coral
};
struct Vine
{
    float x;
    int row;
    float length;
    float phase;
};
struct Icicle
{
    int x;
    int solid_row;
    float len;
    float w;
    float phase;
};
struct Crystal
{
    float x;
    float y;
    float size;
    float angle;
    float phase;
    bool left;
};

float hashf(float x, float y)
{
    const std::uint32_t h = static_cast<std::uint32_t>(x * 73856093.0f) ^
                            static_cast<std::uint32_t>(y * 19349663.0f);
    return static_cast<float>((h ^ (h >> 13)) & 0xffffu) / 65535.0f;
}

class LemmingsGame final : public app::Concept
{
  public:
    explicit LemmingsGame(app::Context &context) : fonts_(context.fonts)
    {
        lemmings::build_world(world_, lemmings::kBuiltinLevels[0]);
        create_textures();
        load_language();
        load_custom_file();
        load_level(0);
    }

    const char *tr(const char *fr, const char *en) const
    {
        return english_ ? en : fr;
    }
    const char *skill_name(int i) const
    {
        return english_ ? kSkillNamesEn[std::clamp(i, 0, kSkillCount - 1)]
                        : kSkillNamesFr[std::clamp(i, 0, kSkillCount - 1)];
    }
    const char *theme_name(int i) const
    {
        return english_ ? kThemeNamesEn[(i % lemmings::kThemeCount + lemmings::kThemeCount) % lemmings::kThemeCount]
                        : kThemeNamesFr[(i % lemmings::kThemeCount + lemmings::kThemeCount) % lemmings::kThemeCount];
    }
    const char *level_title_text(const lemmings::LevelDef &def) const
    {
        if (level_ == kCustomIndex)
            return tr("NIVEAU PERSO", "CUSTOM LEVEL");
        return english_ ? lemmings::kEnglishTitles[level_] : def.title;
    }
    const char *level_subtitle_text(const lemmings::LevelDef &def) const
    {
        if (level_ == kCustomIndex)
            return tr("Niveau personnalise · Editeur", "Custom level · Editor");
        return english_ ? lemmings::kEnglishSubtitles[level_] : def.subtitle;
    }
    void load_language()
    {
        std::string data;
        if (save::read_file(kLangPath, &data, 64))
            english_ = data.rfind("en", 0) == 0;
    }
    void save_language() const
    {
        save::write_atomic(kLangPath, english_ ? "en\n" : "fr\n");
    }
    void toggle_language(ui::Feedback &feedback)
    {
        english_ = !english_;
        save_language();
        feedback.play(audio::Cue::toggle);
    }
    const app::ConceptInfo &info() const override
    {
        static const app::ConceptInfo kInfo{
            "lemmings", "Lemmings PS5", "30 levels + editor", "concepts/lemmings.cpp",
            audio::SoundSet::glass, Color::rgb(0xffc857), {}};
        return kInfo;
    }

    void update(const InputFrame &input, float dt, ui::Feedback &feedback) override
    {
        dt = std::clamp(dt, 0.0f, 0.05f);
        anim_time_ += dt;
        if (hatch_pulse_ > 0.0f)
            hatch_pulse_ = std::max(0.0f, hatch_pulse_ - dt * 3.2f);
        if (cursor_flash_ > 0.0f)
            cursor_flash_ = std::max(0.0f, cursor_flash_ - dt * 4.0f);
        if (editor_)
        {
            update_editor(input, dt, feedback);
            return;
        }
        if (editor_test_ && modal_ == Modal::none && input.is_pressed(Action::menu))
        {
            return_from_test();
            feedback.play(audio::Cue::modal_close);
            return;
        }

        if (modal_ == Modal::pause_menu)
        {
            update_pause_menu(input, dt, feedback);
            return;
        }
        if (modal_ == Modal::won || modal_ == Modal::lost)
        {
            modal_t_ += dt;
            update_confetti(dt);
            if (input.is_pressed(Action::confirm) || input.is_pressed(Action::touch) ||
                (editor_test_ && input.is_pressed(Action::menu)))
            {
                if (editor_test_)
                {
                    return_from_test();
                    feedback.play(audio::Cue::modal_close);
                    return;
                }
                if (modal_ == Modal::won && level_ + 1 < level_count())
                    load_level(level_ + 1);
                else
                    load_level(level_);
                feedback.play(audio::Cue::new_game);
                feedback.rumble(0.2f, 0.1f);
            }
            else if (input.is_pressed(Action::menu))
            {
                g_quit_requested = true;
            }
            return;
        }
        if (paused_)
        {
            if (input.is_pressed(Action::back) || input.is_pressed(Action::confirm))
            {
                paused_ = false;
                feedback.play(audio::Cue::toggle);
                return;
            }
            if (input.is_pressed(Action::menu))
            {
                open_pause_menu(feedback);
                return;
            }
            if (input.is_pressed(Action::touch))
            {
                reset_level(true);
                feedback.play(audio::Cue::new_game);
            }
            return;
        }

        if (input.is_pressed(Action::menu))
        {
            open_pause_menu(feedback);
            return;
        }
        if (input.is_pressed(Action::back))
        {
            paused_ = true;
            feedback.play(audio::Cue::toggle);
            return;
        }
        if (input.is_pressed(Action::touch))
        {
            reset_level(true);
            feedback.play(audio::Cue::new_game);
            return;
        }

        // Cursor: analog stick, d-pad and touchpad swipe all move the reticle.
        float mx = input.stick_x;
        float my = input.stick_y;
        if (input.is_pressed(Action::left) || input.is_held(Action::left) || input.nav == Direction::left)
            mx -= 1.0f;
        if (input.is_pressed(Action::right) || input.is_held(Action::right) || input.nav == Direction::right)
            mx += 1.0f;
        if (input.is_pressed(Action::up) || input.is_held(Action::up) || input.nav == Direction::up)
            my -= 1.0f;
        if (input.is_pressed(Action::down) || input.is_held(Action::down) || input.nav == Direction::down)
            my += 1.0f;
        if (input.finger.down)
        {
            cursor_x_ = std::clamp(input.finger.x * kWorldW, 2.0f, kWorldW - 2.0f);
            cursor_y_ = std::clamp(input.finger.y * kWorldH, 2.0f, kWorldH - 2.0f);
        }
        else
        {
            const float len = std::sqrt(mx * mx + my * my);
            if (len > 0.01f)
            {
                const float analog = std::min(1.0f, len);
                const float sp = (std::abs(input.stick_x) + std::abs(input.stick_y) > 0.01f
                                      ? kCursorSpeed
                                      : kPadCursorSpeed) *
                                 analog;
                cursor_x_ = std::clamp(cursor_x_ + mx / len * sp * dt, 2.0f, kWorldW - 2.0f);
                cursor_y_ = std::clamp(cursor_y_ + my / len * sp * dt, 2.0f, kWorldH - 2.0f);
            }
        }

        if (input.is_pressed(Action::page_prev) || input.is_pressed(Action::page_next))
        {
            const int delta = input.is_pressed(Action::page_next) ? 1 : -1;
            selected_skill_ = (selected_skill_ + delta + kSkillCount) % kSkillCount;
            feedback.play(audio::Cue::tab, 1.0f, delta > 0 ? 0.25f : -0.25f, 0.8f);
        }
        if (input.is_pressed(Action::west) || input.is_pressed(Action::north))
            feedback.play(audio::Cue::tick, 1.0f, 0.0f, 0.6f);

        if (input.is_pressed(Action::confirm))
            try_assign(feedback);

        const bool fast = input.trigger_r > 0.4f;
        speed_ = fast ? 3.0f : 1.0f;

        accum_ += dt * speed_;
        int guard = 0;
        while (accum_ >= kStep && guard++ < 32)
        {
            sim_step(kStep, feedback);
            accum_ -= kStep;
            if (modal_ != Modal::none)
                break;
        }
        if (modal_ == Modal::none)
            update_world_particles(dt * speed_);
        update_hover();
    }

    void draw(app::Frame &frame) const override
    {
        if (editor_)
        {
            draw_editor(frame);
            return;
        }
        const_cast<LemmingsGame *>(this)->flush_terrain();

        DrawList &L = frame.scene;
        const Color white = col(0xffffff);
        L.image(bg_tex_, {0.0f, kWorldTop, 1920.0f, kPlayH}, {0, 0, 1, 1}, white);
        draw_sky_fx(L);
        L.image(terrain_tex_, {0.0f, kWorldTop, 1920.0f, kPlayH}, {0, 0, 1, 1}, white);
        draw_scenery(L);
        draw_hatch(L);
        draw_exit(L);
        draw_lemmings(L);
        draw_world_particles(L);
        if (modal_ == Modal::none && !paused_)
            draw_cursor(L);
        draw_hud(L);

        DrawList &O = frame.overlay;
        if (modal_ == Modal::won || modal_ == Modal::lost)
        {
            draw_confetti(O);
            draw_end_modal(O);
        }
        else if (modal_ == Modal::pause_menu)
        {
            draw_pause_menu(O);
        }
        else if (paused_)
        {
            draw_quick_pause(O);
        }
    }

    std::span<const app::TourStep> tour() const override
    {
        static constexpr app::TourStep kTour[] = {
            {0.05f, action_bit(Action::confirm), Direction::none, "depart", 0, 0, 0, 0, 0, false},
            {0.85f, 0, Direction::none, "creuse", 0, 0, 0, 0, 0, false},
            {1.70f, 0, Direction::none, "galerie", 0, 0, 0, 0, 0, false},
            {2.60f, 0, Direction::none, "passage", 0, 0, 0, 0, 0, false},
            {3.30f, 0, Direction::none, "sortie", 0, 0, 0, 0, 0, false},
            {24.00f, 0, Direction::none, "victoire", 0, 0, 0, 0, 0, false},
        };
        return kTour;
    }

  private:
    // ---------------------------------------------------------------- setup
    void create_textures()
    {
        std::vector<std::uint8_t> bg;
        lemmings::paint_background(bg, lemmings::Theme::Sunset);
        make_texture(bg_tex_, bg, false);
        terrain_tex_ = 0;
        glGenTextures(1, &terrain_tex_);
        glBindTexture(GL_TEXTURE_2D, terrain_tex_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, lemmings::kTexW, lemmings::kTexH, 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, world_.rgba.data());
    }

    static void make_texture(GLuint &tex, const std::vector<std::uint8_t> &rgba, bool nearest)
    {
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        const GLint filter = nearest ? GL_NEAREST : GL_LINEAR;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, lemmings::kTexW, lemmings::kTexH, 0, GL_RGBA,
                     GL_UNSIGNED_BYTE, rgba.data());
    }

    void upload_terrain_full()
    {
        glBindTexture(GL_TEXTURE_2D, terrain_tex_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, lemmings::kTexW, lemmings::kTexH, GL_RGBA,
                        GL_UNSIGNED_BYTE, world_.rgba.data());
        dirty_ = false;
    }

    void mark_dirty(int x0, int y0, int x1, int y1)
    {
        x0 = std::max(0, x0 - 2);
        y0 = std::max(0, y0 - 2);
        x1 = std::min(lemmings::kWorldW, x1 + 2);
        y1 = std::min(lemmings::kWorldH, y1 + 2);
        if (!dirty_)
        {
            dirty_x0_ = x0;
            dirty_y0_ = y0;
            dirty_x1_ = x1;
            dirty_y1_ = y1;
            dirty_ = true;
        }
        else
        {
            dirty_x0_ = std::min(dirty_x0_, x0);
            dirty_y0_ = std::min(dirty_y0_, y0);
            dirty_x1_ = std::max(dirty_x1_, x1);
            dirty_y1_ = std::max(dirty_y1_, y1);
        }
    }

    void flush_terrain()
    {
        if (!dirty_)
            return;
        const int x0 = std::clamp(dirty_x0_, 0, lemmings::kWorldW);
        const int y0 = std::clamp(dirty_y0_, 0, lemmings::kWorldH);
        const int x1 = std::clamp(dirty_x1_, 0, lemmings::kWorldW);
        const int y1 = std::clamp(dirty_y1_, 0, lemmings::kWorldH);
        dirty_ = false;
        if (x1 <= x0 || y1 <= y0)
            return;
        lemmings::paint_terrain_rect(world_, x0, y0, x1, y1, theme_);
        const int px0 = x0 * lemmings::kTexScale;
        const int py0 = y0 * lemmings::kTexScale;
        const int px1 = x1 * lemmings::kTexScale;
        const int py1 = y1 * lemmings::kTexScale;
        const int w = px1 - px0;
        const int h = py1 - py0;
        std::vector<std::uint8_t> tmp(static_cast<std::size_t>(w) * h * 4);
        for (int y = 0; y < h; ++y)
        {
            const std::size_t src =
                (static_cast<std::size_t>(y + py0) * lemmings::kTexW + px0) * 4;
            std::copy_n(world_.rgba.begin() + static_cast<std::ptrdiff_t>(src),
                        static_cast<std::size_t>(w) * 4,
                        tmp.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) * w * 4));
        }
        glBindTexture(GL_TEXTURE_2D, terrain_tex_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, px0, py0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, tmp.data());
    }
    int level_count() const
    {
        return kBuiltinCount + (custom_.valid ? 1 : 0);
    }

    lemmings::LevelDef custom_def() const
    {
        lemmings::LevelDef d{};
        d.title = english_ ? "CUSTOM LEVEL" : "NIVEAU PERSO";
        d.subtitle = english_ ? "Custom level · Editor" : "Niveau personnalise · Editeur";
        d.theme = custom_.theme;
        d.accent = theme_accent(custom_.theme);
        for (int i = 0; i < kSkillCount; ++i)
            d.skills[i] = 20;
        d.total = 10;
        d.required = std::clamp(custom_.required, 1, 10);
        d.time_limit = 300.0f;
        d.spawn_interval = 1.25f;
        d.spawn_x = custom_.spawn_x;
        d.spawn_y = custom_.spawn_y;
        d.exit_x = custom_.exit_x;
        d.floor_y = custom_.floor_y;
        d.default_skill = 7;
        d.layout = 8;
        return d;
    }

    void load_level(int index)
    {
        const int count = level_count();
        level_ = std::clamp(index, 0, count - 1);
        def_ = level_ == kCustomIndex ? custom_def() : lemmings::kBuiltinLevels[level_];
        theme_ = def_.theme;
        accent_ = col(def_.accent);
        if (level_ == kCustomIndex)
        {
            if (custom_.cells.size() != static_cast<std::size_t>(lemmings::kWorldW) * lemmings::kWorldH)
                lemmings::build_editor_template(world_, theme_);
            else
                world_.cells = custom_.cells;
            world_.rgba.assign(static_cast<std::size_t>(lemmings::kTexW) * lemmings::kTexH * 4, 0);
            lemmings::paint_terrain_rect(world_, 0, 0, lemmings::kWorldW, lemmings::kWorldH, theme_);
        }
        else
        {
            lemmings::build_world(world_, def_);
        }
        dirty_ = false;
        upload_terrain_full();
        update_background_texture();
        lemmings_.clear();
        particles_.clear();
        confetti_.clear();
        spawned_ = 0;
        saved_ = 0;
        for (int i = 0; i < kSkillCount; ++i)
            skills_[i] = def_.skills[i];
        selected_skill_ = def_.default_skill;
        time_left_ = def_.time_limit;
        spawn_timer_ = 0.5f;
        accum_ = 0.0f;
        dig_sound_timer_ = 0.0f;
        ambient_timer_ = 0.0f;
        paused_ = false;
        modal_ = Modal::none;
        modal_t_ = 0.0f;
        menu_index_ = 0;
        speed_ = 1.0f;
        spawn_x_ = def_.spawn_x;
        spawn_y_ = def_.spawn_y;
        exit_x_ = def_.exit_x;
        floor_y_ = def_.floor_y;
        cursor_x_ = def_.spawn_x;
        cursor_y_ = def_.spawn_y + 46.0f;
        cursor_flash_ = 0.0f;
        hover_index_ = -1;
        hovered_any_ = false;
        hatch_pulse_ = 0.0f;
        flash_text_ = 0.0f;
        rebuild_scenery();
    }

    void reset_level(bool)
    {
        load_level(level_);
    }

    void update_background_texture()
    {
        std::vector<std::uint8_t> bg;
        lemmings::paint_background(bg, theme_);
        glBindTexture(GL_TEXTURE_2D, bg_tex_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, lemmings::kTexW, lemmings::kTexH, GL_RGBA,
                        GL_UNSIGNED_BYTE, bg.data());
    }

    void rebuild_scenery()
    {
        flowers_.clear();
        vines_.clear();
        icicles_.clear();
        const lemmings::Theme th = theme_;
        // Flowers, cacti, corals or alpine pines on exposed top surfaces.
        for (int x = 52; x < 588; x += 27)
        {
            for (int y = 3; y < lemmings::kWorldH - 3; ++y)
            {
                const std::uint8_t m = world_.cell(x, y);
                const bool cap = m == lemmings::Grass ||
                                 (m == lemmings::Snow && (th == lemmings::Theme::Mountain ||
                                                          th == lemmings::Theme::Ice ||
                                                          th == lemmings::Theme::Sea));
                if (!cap || world_.cell(x, y - 1) != lemmings::Air || world_.cell(x, y + 1) == lemmings::Air)
                    continue;
                if (hashf(static_cast<float>(x) * 1.3f, static_cast<float>(y) * 0.7f) < 0.62f)
                    continue;
                if (std::abs(x - spawn_x_) < 28.0f && std::abs(y - spawn_y_) < 74.0f)
                    continue;
                Flower f;
                f.x = static_cast<float>(x) + hashf(static_cast<float>(x), static_cast<float>(y)) * 0.8f;
                f.base_y = static_cast<float>(y);
                f.sway = hashf(static_cast<float>(x + 3), static_cast<float>(y + 1)) * 6.28f;
                static constexpr std::uint32_t kFlowerColors[] = {0xff8fab, 0xfff3c4, 0x7ee8ff,
                                                                  0xffc857, 0xb69cff};
                if (th == lemmings::Theme::Mountain && m == lemmings::Snow)
                {
                    f.kind = 1;
                    f.hex = 0x2e6b4a;
                }
                else if (th == lemmings::Theme::Ice)
                {
                    if (hashf(static_cast<float>(x + 9), static_cast<float>(y)) < 0.45f)
                        continue;
                    f.kind = 1;
                    f.hex = 0x3a7a8a;
                }
                else if (th == lemmings::Theme::Desert)
                {
                    if (m != lemmings::Grass)
                        continue;
                    f.kind = 2;
                    f.hex = hashf(static_cast<float>(x + 2), static_cast<float>(y + 4)) > 0.5f ? 0xff8fab : 0xfff3c4;
                }
                else if (th == lemmings::Theme::Sea)
                {
                    f.kind = 3;
                    f.hex = hashf(static_cast<float>(x + 2), static_cast<float>(y + 4)) > 0.5f ? 0xff8fae : 0x6fe7d8;
                }
                else if (m == lemmings::Grass)
                {
                    f.kind = 0;
                    f.hex = kFlowerColors[static_cast<int>(hashf(static_cast<float>(x + 5), static_cast<float>(y + 2)) * 4.99f)];
                }
                else
                {
                    continue;
                }
                flowers_.push_back(f);
                if (flowers_.size() > 34)
                    break;
            }
        }
        // Hanging vines, kelp or dry roots under exposed undersides.
        if (th != lemmings::Theme::Brick)
        {
            const float chance = th == lemmings::Theme::Jungle ? 0.50f
                                 : th == lemmings::Theme::Sea    ? 0.56f
                                 : th == lemmings::Theme::Desert ? 0.30f
                                 : th == lemmings::Theme::Mountain ? 0.28f
                                                                   : 0.40f;
            for (int x = 52; x < 588; x += 23)
            {
                const int ix = x + static_cast<int>(hashf(static_cast<float>(x), 7.0f) * 3.0f);
                for (int y = 26; y < lemmings::kWorldH - 12; ++y)
                {
                    if (world_.cell(ix, y) == lemmings::Air || world_.cell(ix, y + 1) != lemmings::Air ||
                        world_.cell(ix, y - 1) == lemmings::Air)
                        continue;
                    if (std::abs(ix - spawn_x_) < 26.0f && y < static_cast<int>(spawn_y_) + 24)
                        continue;
                    if (hashf(static_cast<float>(ix) * 0.7f, static_cast<float>(y) * 1.1f) > chance)
                        continue;
                    Vine v;
                    v.x = static_cast<float>(ix) + 0.5f;
                    v.row = y;
                    v.length = 9.0f + hashf(static_cast<float>(ix), static_cast<float>(y + 5)) * 19.0f;
                    v.phase = hashf(static_cast<float>(ix + 2), static_cast<float>(y)) * 6.28f;
                    vines_.push_back(v);
                }
            }
        }
        // Icicles on ice and mountain levels.
        if (th == lemmings::Theme::Ice || th == lemmings::Theme::Mountain)
        {
            const float chance = th == lemmings::Theme::Ice ? 0.68f : 0.28f;
            for (int x = 50; x < 590; x += 6)
            {
                const int ix = x + static_cast<int>(hashf(static_cast<float>(x), 13.0f) * 3.0f);
                for (int y = 6; y < lemmings::kWorldH - 8; ++y)
                {
                    if (world_.cell(ix, y) == lemmings::Air || world_.cell(ix, y + 1) != lemmings::Air)
                        continue;
                    if (std::abs(ix - spawn_x_) < 28.0f && y < 78)
                        continue;
                    if (hashf(static_cast<float>(ix) * 1.1f, static_cast<float>(y) * 0.9f) > chance)
                        continue;
                    Icicle ic;
                    ic.x = ix;
                    ic.solid_row = y;
                    ic.len = 5.0f + hashf(static_cast<float>(ix), static_cast<float>(y + 3)) * 12.0f;
                    ic.w = 3.2f + hashf(static_cast<float>(ix + 1), static_cast<float>(y + 2)) * 3.2f;
                    ic.phase = hashf(static_cast<float>(ix), static_cast<float>(y + 7)) * 6.28f;
                    icicles_.push_back(ic);
                }
            }
        }
    }

    // ---------------------------------------------------------- custom level file
    bool load_custom_file()
    {
        std::string data;
        if (!save::read_file(kCustomLevelPath, &data, 1u << 20))
            return false;
        const save::Decoded decoded = save::decode(save::Kind::game, data);
        if (!decoded.ok || decoded.payload.size() < 24)
            return false;
        const unsigned char *p = reinterpret_cast<const unsigned char *>(decoded.payload.data());
        if (p[0] != 'L' || p[1] != 'M' || p[2] != 'P' || p[3] != '1')
            return false;
        CustomLevel c;
        c.theme = static_cast<lemmings::Theme>(std::clamp(static_cast<int>(p[4]), 0, lemmings::kThemeCount - 1));
        c.required = std::clamp(static_cast<int>(p[5]), 1, 10);
        c.total = 10;
        float vals[4];
        std::memcpy(vals, p + 8, sizeof(vals));
        c.spawn_x = std::clamp(vals[0], 20.0f, 620.0f);
        c.spawn_y = std::clamp(vals[1], 56.0f, 290.0f);
        c.exit_x = std::clamp(vals[2], 20.0f, 620.0f);
        c.floor_y = std::clamp(vals[3], 50.0f, 296.0f);
        c.cells.assign(static_cast<std::size_t>(lemmings::kWorldW) * lemmings::kWorldH, lemmings::Air);
        std::size_t out = 0;
        std::size_t pos = 24;
        while (pos + 3 <= decoded.payload.size() && out < c.cells.size())
        {
            const unsigned int run = static_cast<unsigned int>(p[pos]) |
                                     (static_cast<unsigned int>(p[pos + 1]) << 8);
            const std::uint8_t val = p[pos + 2];
            pos += 3;
            if (run == 0)
                continue;
            const std::size_t n = std::min<std::size_t>(run, c.cells.size() - out);
            std::fill_n(c.cells.begin() + static_cast<std::ptrdiff_t>(out), n, val);
            out += n;
        }
        if (out != c.cells.size())
            return false;
        c.valid = true;
        custom_ = std::move(c);
        return true;
    }

    bool save_custom_file() const
    {
        if (custom_.cells.size() != static_cast<std::size_t>(lemmings::kWorldW) * lemmings::kWorldH)
            return false;
        std::string payload;
        payload.reserve(1024);
        auto push8 = [&](std::uint8_t v) { payload.push_back(static_cast<char>(v)); };
        push8('L');
        push8('M');
        push8('P');
        push8('1');
        push8(static_cast<std::uint8_t>(custom_.theme));
        push8(static_cast<std::uint8_t>(std::clamp(custom_.required, 1, 10)));
        push8(10);
        push8(0);
        const float vals[4] = {custom_.spawn_x, custom_.spawn_y, custom_.exit_x, custom_.floor_y};
        for (float v : vals)
        {
            unsigned char bytes[4];
            std::memcpy(bytes, &v, 4);
            for (int i = 0; i < 4; ++i)
                push8(bytes[i]);
        }
        // RLE: u16 count, u8 value
        std::size_t i = 0;
        const std::size_t n = custom_.cells.size();
        while (i < n)
        {
            const std::uint8_t v = custom_.cells[i];
            std::size_t run = 1;
            while (i + run < n && custom_.cells[i + run] == v && run < 65535)
                ++run;
            push8(static_cast<std::uint8_t>(run & 0xff));
            push8(static_cast<std::uint8_t>((run >> 8) & 0xff));
            push8(v);
            i += run;
        }
        const std::string encoded = save::encode(save::Kind::game, 1, payload);
        const std::string error = save::write_atomic(kCustomLevelPath, encoded);
        if (!error.empty())
            return false;
        return true;
    }

    // --------------------------------------------------------------- terrain
    bool solid_at(int x, int y) const
    {
        if (x < 0 || x >= lemmings::kWorldW)
            return true;
        if (y < 0 || y >= lemmings::kWorldH)
            return false;
        return world_.cell(x, y) != lemmings::Air;
    }
    bool diggable_at(int x, int y) const
    {
        if (x < 0 || x >= lemmings::kWorldW || y < 0 || y >= lemmings::kWorldH)
            return false;
        return lemmings::is_diggable(world_.cell(x, y));
    }
    bool carve_disk(float cx, float cy, float r)
    {
        const int x0 = static_cast<int>(std::floor(cx - r));
        const int x1 = static_cast<int>(std::ceil(cx + r));
        const int y0 = static_cast<int>(std::floor(cy - r));
        const int y1 = static_cast<int>(std::ceil(cy + r));
        const float r2 = r * r;
        bool changed = false;
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                const float dx = static_cast<float>(x) + 0.5f - cx;
                const float dy = static_cast<float>(y) + 0.5f - cy;
                if (dx * dx + dy * dy > r2)
                    continue;
                if (!diggable_at(x, y))
                    continue;
                world_.set_cell(x, y, lemmings::Air);
                changed = true;
            }
        }
        if (changed)
            mark_dirty(x0, y0, x1 + 1, y1 + 1);
        return changed;
    }
    void add_bricks(float cx, float top_y)
    {
        const int x0 = static_cast<int>(std::floor(cx - 2.4f));
        const int x1 = static_cast<int>(std::floor(cx + 2.4f));
        const int y0 = static_cast<int>(std::floor(top_y));
        const int y1 = y0 + 2;
        bool changed = false;
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                if (x < 1 || x >= lemmings::kWorldW - 1 || y < 0 || y >= lemmings::kWorldH)
                    continue;
                if (world_.cell(x, y) == lemmings::Air)
                {
                    world_.set_cell(x, y, lemmings::Brick);
                    changed = true;
                }
            }
        }
        if (changed)
            mark_dirty(x0, y0, x1 + 1, y1 + 1);
    }
    bool any_diggable(int x0, int y0, int x1, int y1) const
    {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                if (diggable_at(x, y))
                    return true;
        return false;
    }
    bool soil_below(float x, float y) const
    {
        // Sample below the carved pocket (disk bottom is y + 3.6 + 6.8), not
        // inside it: the digger descends while there is still soil ahead.
        const int ix = static_cast<int>(std::floor(x));
        const int y0 = static_cast<int>(std::floor(y + 11.0f));
        const int y1 = static_cast<int>(std::floor(y + 16.0f));
        for (int yy = y0; yy <= y1; ++yy)
            for (int xx = ix - 3; xx <= ix + 3; ++xx)
                if (diggable_at(xx, yy))
                    return true;
        return false;
    }

    // ------------------------------------------------------------- particles
    void spawn_particle(const Particle &p) { particles_.push_back(p); }
    void spawn_confetti()
    {
        static constexpr std::uint32_t kColors[] = {0xffc857, 0xff6b81, 0x5eead4, 0x8b5cf6,
                                                    0x7ee24a, 0xff9f43, 0x63b3ff, 0xfff3c4};
        for (int i = 0; i < 150; ++i)
        {
            Particle p;
            p.kind = PKind::confetti;
            p.x = hashf(static_cast<float>(i), 1.0f) * kWorldW;
            p.y = -40.0f - hashf(static_cast<float>(i), 2.0f) * 160.0f;
            p.vx = (hashf(static_cast<float>(i), 3.0f) - 0.5f) * 46.0f;
            p.vy = 30.0f + hashf(static_cast<float>(i), 4.0f) * 70.0f;
            p.life = p.max_life = 4.0f + hashf(static_cast<float>(i), 5.0f) * 4.0f;
            p.size = 3.2f + hashf(static_cast<float>(i), 6.0f) * 3.0f;
            p.rot = hashf(static_cast<float>(i), 7.0f) * 6.28f;
            p.spin = (hashf(static_cast<float>(i), 8.0f) - 0.5f) * 8.0f;
            p.gravity = 55.0f;
            p.color = col(kColors[i % 8], 0.95f);
            confetti_.push_back(p);
        }
    }
    void spawn_dirt(float x, float y, int count, float power)
    {
        for (int i = 0; i < count; ++i)
        {
            const float a = hashf(x + static_cast<float>(i), y + anim_time_) * 6.28f;
            const float sp = (0.4f + hashf(anim_time_, static_cast<float>(i))) * power;
            Particle p;
            p.kind = PKind::dirt;
            p.x = x + std::cos(a) * 3.0f;
            p.y = y + std::sin(a) * 2.0f;
            p.vx = std::cos(a) * sp * 24.0f;
            p.vy = -std::abs(std::sin(a)) * sp * 30.0f - 8.0f;
            p.life = p.max_life = 0.35f + hashf(static_cast<float>(i), 9.0f) * 0.35f;
            p.size = 1.3f + hashf(static_cast<float>(i), 10.0f) * 1.7f;
            p.gravity = 180.0f;
            p.rot = a;
            p.spin = (hashf(static_cast<float>(i), 11.0f) - 0.5f) * 12.0f;
            static constexpr std::uint32_t kDirt[] = {0x9a5f3d, 0x7a442c, 0xc28a5c, 0x5b3524};
            p.color = col(kDirt[i % 4], 0.95f);
            spawn_particle(p);
        }
    }
    void spawn_dust(float x, float y, int count, std::uint32_t hex = 0xe9d9c4)
    {
        for (int i = 0; i < count; ++i)
        {
            const float a = hashf(x + i, y) * 6.28f;
            Particle p;
            p.kind = PKind::dust;
            p.x = x + std::cos(a) * 2.0f;
            p.y = y + std::sin(a) * 1.5f;
            p.vx = std::cos(a) * 9.0f;
            p.vy = -4.0f - std::abs(std::sin(a)) * 8.0f;
            p.life = p.max_life = 0.45f + hashf(i, y) * 0.35f;
            p.size = 1.4f + hashf(x, i) * 1.8f;
            p.color = col(hex, 0.55f);
            spawn_particle(p);
        }
    }
    void spawn_sparkle(float x, float y, int count, std::uint32_t hex = 0xffe08a)
    {
        for (int i = 0; i < count; ++i)
        {
            const float a = hashf(x + i * 1.7f, y + 2.0f) * 6.28f;
            const float sp = 6.0f + hashf(i, y + 5.0f) * 16.0f;
            Particle p;
            p.kind = PKind::sparkle;
            p.x = x;
            p.y = y;
            p.vx = std::cos(a) * sp;
            p.vy = std::sin(a) * sp - 10.0f;
            p.life = p.max_life = 0.6f + hashf(i * 3.0f, y) * 0.7f;
            p.size = 1.2f + hashf(x, i * 5.0f) * 1.4f;
            p.color = col(hex, 1.0f);
            spawn_particle(p);
        }
    }
    void spawn_heart(float x, float y)
    {
        Particle p;
        p.kind = PKind::heart;
        p.x = x;
        p.y = y;
        p.vx = (hashf(x, y) - 0.5f) * 10.0f;
        p.vy = -22.0f;
        p.life = p.max_life = 1.3f;
        p.size = 3.2f;
        p.color = col(0xff6b81, 1.0f);
        spawn_particle(p);
    }
    void update_world_particles(float dt)
    {
        for (auto &p : particles_)
        {
            p.life -= dt;
            p.x += p.vx * dt;
            p.y += p.vy * dt;
            p.vy += p.gravity * dt;
            if (p.kind == PKind::dust || p.kind == PKind::sparkle)
            {
                const float damp = std::pow(0.1f, dt);
                p.vx *= damp;
                p.vy *= damp;
            }
            p.rot += p.spin * dt;
        }
        particles_.erase(
            std::remove_if(particles_.begin(), particles_.end(),
                           [](const Particle &p) { return p.life <= 0.0f || p.y > 330.0f; }),
            particles_.end());
    }
    void update_confetti(float dt)
    {
        for (auto &p : confetti_)
        {
            p.life -= dt;
            p.x += (p.vx + std::sin(p.rot) * 12.0f) * dt;
            p.y += p.vy * dt;
            p.vy += p.gravity * dt;
            p.vy = std::min(p.vy, 130.0f);
            p.rot += p.spin * dt;
        }
        confetti_.erase(
            std::remove_if(confetti_.begin(), confetti_.end(),
                           [](const Particle &p) { return p.life <= 0.0f || p.y > 400.0f; }),
            confetti_.end());
    }

    // ---------------------------------------------------------------- input
    bool can_assign(const Lemming &l, Skill skill) const
    {
        if (l.removed)
            return false;
        if (l.state == Lemming::blocker)
            return true;
        if (skill == Skill::builder || skill == Skill::basher || skill == Skill::miner ||
            skill == Skill::digger)
            return l.state == Lemming::walking;
        if (skill == Skill::climber)
            return !l.climber && (l.state == Lemming::walking || l.state == Lemming::falling);
        if (skill == Skill::floater)
            return !l.floater && (l.state == Lemming::walking || l.state == Lemming::falling);
        if (skill == Skill::bomber)
            return l.bomb_timer <= 0.0f &&
                   (l.state == Lemming::walking || l.state == Lemming::falling);
        // Blocker: release an existing blocker, or block a walker/faller.
        return l.state == Lemming::walking || l.state == Lemming::falling;
    }

    int find_target(float x, float y, float radius) const
    {
        const Skill skill = static_cast<Skill>(selected_skill_);
        int best = -1;
        float best_d = radius * radius;
        for (std::size_t i = 0; i < lemmings_.size(); ++i)
        {
            const Lemming &l = lemmings_[i];
            if (!can_assign(l, skill))
                continue;
            const float dx = x - l.x;
            const float dy = y - (l.y - 9.0f);
            const float d = dx * dx + dy * dy;
            if (d <= best_d)
            {
                best_d = d;
                best = static_cast<int>(i);
            }
        }
        return best;
    }

    bool tool_usable() const
    {
        const Skill skill = static_cast<Skill>(selected_skill_);
        if (skill == Skill::blocker && hover_index_ >= 0 &&
            static_cast<std::size_t>(hover_index_) < lemmings_.size() &&
            lemmings_[static_cast<std::size_t>(hover_index_)].state == Lemming::blocker)
            return true;
        return skills_[selected_skill_] > 0;
    }

    void update_hover()
    {
        hovered_any_ = false;
        hover_index_ = -1;
        if (modal_ != Modal::none || paused_)
            return;
        hover_index_ = find_target(cursor_x_, cursor_y_, kAssignRadius + 3.0f);
        hovered_any_ = hover_index_ >= 0 && tool_usable();
    }

    void try_assign(ui::Feedback &feedback)
    {
        if (modal_ != Modal::none || paused_)
            return;
        const Skill skill = static_cast<Skill>(selected_skill_);
        const int idx = find_target(cursor_x_, cursor_y_, kAssignRadius);
        if (idx < 0)
        {
            feedback.play(audio::Cue::invalid, 1.0f, 0.0f, 0.7f);
            cursor_flash_ = 1.0f;
            return;
        }
        Lemming &l = lemmings_[static_cast<std::size_t>(idx)];
        const bool was_blocker = l.state == Lemming::blocker;
        if (was_blocker)
            l.state = Lemming::walking;
        if (skill == Skill::blocker)
        {
            if (was_blocker)
            {
                // Assigning Blocker to a blocker frees it, at no cost.
                l.anim = 0.0f;
                spawn_dust(l.x, l.y, 6, 0xe8c79f);
                feedback.play(audio::Cue::pickup, 0.9f, 0.0f, 0.8f);
                cursor_flash_ = 0.0f;
                return;
            }
            if (skills_[selected_skill_] <= 0)
            {
                feedback.play(audio::Cue::invalid);
                cursor_flash_ = 1.0f;
                return;
            }
            --skills_[selected_skill_];
            l.state = Lemming::blocker;
            l.anim = 0.0f;
            spawn_dust(l.x, l.y, 8, 0xe8c79f);
            feedback.play(audio::Cue::place, 0.85f, 0.0f, 0.9f);
            feedback.rumble(0.28f, 0.1f);
            cursor_flash_ = 0.0f;
            return;
        }
        if (skills_[selected_skill_] <= 0)
        {
            feedback.play(audio::Cue::invalid);
            cursor_flash_ = 1.0f;
            return;
        }
        if (skill == Skill::climber)
        {
            l.climber = true;
            --skills_[selected_skill_];
            spawn_sparkle(l.x, l.y - 12.0f, 6, 0xffe08a);
            feedback.play(audio::Cue::pickup, 1.1f, 0.0f, 0.9f);
        }
        else if (skill == Skill::floater)
        {
            l.floater = true;
            --skills_[selected_skill_];
            spawn_sparkle(l.x, l.y - 14.0f, 6, 0x9ff4ff);
            feedback.play(audio::Cue::pickup, 1.25f, 0.0f, 0.9f);
        }
        else if (skill == Skill::bomber)
        {
            if (l.bomb_timer > 0.0f)
                return;
            l.bomb_timer = 4.2f;
            --skills_[selected_skill_];
            spawn_sparkle(l.x, l.y - 16.0f, 5, 0xffb347);
            feedback.play(audio::Cue::toggle, 0.8f, 0.0f, 0.9f);
        }
        else if (skill == Skill::builder)
        {
            --skills_[selected_skill_];
            l.state = Lemming::building;
            l.build_left = 12;
            l.build_clock = 0.0f;
            l.anim = 0.0f;
            add_bricks(l.x, l.y);
            spawn_dust(l.x, l.y, 6, 0xe8c79f);
            feedback.play(audio::Cue::place, 1.0f, 0.0f, 0.9f);
            feedback.rumble(0.24f, 0.1f);
        }
        else if (skill == Skill::basher)
        {
            --skills_[selected_skill_];
            l.state = Lemming::bashing;
            l.anim = 0.0f;
            spawn_dust(l.x, l.y, 6, 0xe8c79f);
            feedback.play(audio::Cue::place, 0.9f, 0.0f, 0.9f);
            feedback.rumble(0.24f, 0.1f);
        }
        else if (skill == Skill::miner)
        {
            --skills_[selected_skill_];
            l.state = Lemming::mining;
            l.anim = 0.0f;
            spawn_dust(l.x, l.y, 6, 0xe8c79f);
            feedback.play(audio::Cue::place, 0.95f, 0.0f, 0.9f);
            feedback.rumble(0.24f, 0.1f);
        }
        else // Digger
        {
            --skills_[selected_skill_];
            l.state = Lemming::digging;
            l.anim = 0.0f;
            l.vy = 0.0f;
            spawn_dust(l.x, l.y, 8, 0xe8c79f);
            spawn_sparkle(l.x, l.y - 10.0f, 5, 0xffe08a);
            feedback.play(audio::Cue::place, 1.0f, 0.0f, 0.9f);
            feedback.rumble(0.28f, 0.1f);
        }
        cursor_flash_ = 0.0f;
        hover_index_ = -1;
        hovered_any_ = false;
    }

    void open_pause_menu(ui::Feedback &feedback)
    {
        modal_ = Modal::pause_menu;
        modal_t_ = 0.0f;
        menu_index_ = 0;
        feedback.play(audio::Cue::modal_open);
    }

    void update_pause_menu(const InputFrame &input, float dt, ui::Feedback &feedback)
    {
        modal_t_ += dt;
        const bool up = input.is_pressed(Action::up) || input.nav == Direction::up;
        const bool down = input.is_pressed(Action::down) || input.nav == Direction::down;
        if (up)
        {
            menu_index_ = (menu_index_ + 5) % 6;
            feedback.play(audio::Cue::focus);
        }
        else if (down)
        {
            menu_index_ = (menu_index_ + 1) % 6;
            feedback.play(audio::Cue::focus);
        }
        const bool close = input.is_pressed(Action::back) || input.is_pressed(Action::menu);
        if (close)
        {
            modal_ = Modal::none;
            feedback.play(audio::Cue::modal_close);
            return;
        }
        if (!input.is_pressed(Action::confirm))
            return;
        if (menu_index_ == 0)
        {
            modal_ = Modal::none;
            feedback.play(audio::Cue::modal_close);
        }
        else if (menu_index_ == 1)
        {
            load_level(level_);
            feedback.play(audio::Cue::new_game);
            feedback.rumble(0.2f, 0.1f);
        }
        else if (menu_index_ == 2)
        {
            load_level((level_ + 1) % level_count());
            feedback.play(audio::Cue::new_game);
            feedback.rumble(0.2f, 0.1f);
        }
        else if (menu_index_ == 3)
        {
            enter_editor();
            feedback.play(audio::Cue::open);
        }
        else if (menu_index_ == 4)
        {
            toggle_language(feedback);
        }
        else
        {
            g_quit_requested = true;
        }
    }

    void finish_level(bool won, ui::Feedback &feedback)
    {
        if (modal_ != Modal::none)
            return;
        if (won)
        {
            modal_ = Modal::won;
            spawn_confetti();
            feedback.play(audio::Cue::complete);
            feedback.rumble(0.4f, 0.35f);
        }
        else
        {
            modal_ = Modal::lost;
            feedback.play(audio::Cue::game_over);
            feedback.rumble(0.25f, 0.2f);
        }
        modal_t_ = 0.0f;
        paused_ = false;
    }

    // ------------------------------------------------------------ simulation
    void spawn_lemming(ui::Feedback &feedback)
    {
        Lemming l;
        l.x = spawn_x_;
        l.y = spawn_y_;
        l.dir = (spawned_ % 2 == 0) ? 1 : -1;
        l.state = Lemming::falling;
        l.vy = 0.0f;
        l.fall_start = l.y;
        l.phase = hashf(static_cast<float>(spawned_), 5.0f) * 6.28f;
        l.anim = l.phase;
        lemmings_.push_back(l);
        ++spawned_;
        hatch_pulse_ = 1.0f;
        spawn_dust(spawn_x_, spawn_y_ + 4.0f, 7, 0xffe6b0);
        spawn_sparkle(spawn_x_, spawn_y_, 4, 0xffd27a);
        feedback.play(audio::Cue::spawn, 1.0f + 0.04f * static_cast<float>(spawned_ % 4), 0.0f,
                      0.75f);
        feedback.rumble(0.1f, 0.05f);
    }

    void kill_lemming(Lemming &l, float x, float y)
    {
        l.removed = true;
        l.saved = false;
        spawn_dust(x, y - 2.0f, 10, 0xe8d7c0);
        spawn_sparkle(x, y - 4.0f, 4, 0xffd27a);
    }

    void check_exit(Lemming &l, ui::Feedback &feedback)
    {
        if (l.removed || l.state == Lemming::digging || l.state == Lemming::blocker)
            return;
        if (l.y >= floor_y_ - 17.0f && l.y <= floor_y_ + 2.0f &&
            std::abs(l.x - exit_x_) <= 15.0f)
        {
            l.removed = true;
            l.saved = true;
            ++saved_;
            spawn_sparkle(exit_x_, floor_y_ - 16.0f, 12, 0xffe08a);
            spawn_heart(exit_x_ + (hashf(static_cast<float>(saved_), 1.0f) - 0.5f) * 18.0f,
                        floor_y_ - 20.0f);
            feedback.play(audio::Cue::notify,
                          1.0f + 0.08f * static_cast<float>(saved_ % 5), 0.2f, 0.9f);
            feedback.rumble(0.18f, 0.08f);
        }
    }

    void sim_step(float dt, ui::Feedback &feedback)
    {
        if (modal_ != Modal::none)
            return;
        const lemmings::LevelDef &def = def_;
        time_left_ -= dt;
        if (time_left_ <= 0.0f)
        {
            time_left_ = 0.0f;
            finish_level(false, feedback);
            return;
        }

        spawn_timer_ -= dt;
        if (spawn_timer_ <= 0.0f && spawned_ < def.total)
        {
            spawn_lemming(feedback);
            spawn_timer_ = def.spawn_interval;
        }

        bool any_digging = false;
        for (Lemming &l : lemmings_)
        {
            if (l.removed)
                continue;
            if (l.bomb_timer > 0.0f)
            {
                l.bomb_timer -= dt;
                if (l.bomb_timer <= 0.0f)
                {
                    l.bomb_timer = 0.0f;
                    const float ex = l.x;
                    const float ey = l.y - 8.0f;
                    carve_disk(ex, ey, 13.0f);
                    spawn_dust(ex, ey, 22, 0xffd9a0);
                    spawn_sparkle(ex, ey, 16, 0xff9d4d);
                    spawn_dirt(ex, ey, 12, 1.4f);
                    kill_lemming(l, l.x, l.y);
                    feedback.play(audio::Cue::explode, 0.9f, 0.0f, 0.85f);
                    feedback.rumble(0.45f, 0.25f);
                    continue;
                }
            }

            if (l.state == Lemming::walking)
            {
                l.anim += dt * 9.5f;
                const float nx = l.x + static_cast<float>(l.dir) * kWalkSpeed * dt;
                const int check_x = static_cast<int>(std::floor(nx + static_cast<float>(l.dir) * 4.5f));
                const int row_hi = static_cast<int>(std::floor(l.y - 11.0f));
                const int row_lo = static_cast<int>(std::floor(l.y - 5.0f));
                if (solid_at(check_x, row_hi) || solid_at(check_x, row_lo))
                {
                    if (l.climber)
                    {
                        l.state = Lemming::climbing;
                        l.anim = 0.0f;
                    }
                    else
                    {
                        l.dir = -l.dir;
                    }
                }
                else
                {
                    l.x = nx;
                    const int ix = static_cast<int>(std::floor(l.x));
                    const int iy = static_cast<int>(std::floor(l.y + 0.001f));
                    if (!solid_at(ix, iy))
                    {
                        l.state = Lemming::falling;
                        l.vy = 0.0f;
                        l.fall_start = l.y;
                    }
                    else
                    {
                        l.y = static_cast<float>(iy);
                    }
                }
                if (l.state == Lemming::walking)
                {
                    for (const Lemming &b : lemmings_)
                    {
                        if (b.removed || b.state != Lemming::blocker)
                            continue;
                        if (std::abs(l.y - b.y) < 12.0f && std::abs(l.x - b.x) < 7.5f)
                        {
                            l.dir = (l.x < b.x) ? -1 : 1;
                            break;
                        }
                    }
                }
            }
            else if (l.state == Lemming::falling)
            {
                l.anim += dt * 6.0f;
                const float max_fall = l.floater ? 46.0f : kMaxFall;
                l.vy = std::min(l.vy + kGravity * dt, max_fall);
                const float ny = l.y + l.vy * dt;
                if (ny > kWorldH + 2.0f)
                {
                    kill_lemming(l, l.x, kWorldH + 2.0f);
                    spawn_dust(l.x, kWorldH - 4.0f, 8, 0xd9c8b3);
                    feedback.play(audio::Cue::drop, 0.8f, 0.0f, 0.6f);
                    continue;
                }
                const int ix = static_cast<int>(std::floor(l.x));
                const int iy = static_cast<int>(std::floor(ny));
                if (solid_at(ix, iy) && l.vy > 0.0f)
                {
                    const float landed = static_cast<float>(iy);
                    const float dist = landed - l.fall_start;
                    l.y = landed;
                    l.vy = 0.0f;
                    if (dist > kSplatDistance && !l.floater)
                    {
                        kill_lemming(l, l.x, landed);
                        feedback.play(audio::Cue::explode, 0.7f, 0.0f, 0.5f);
                        continue;
                    }
                    l.state = Lemming::walking;
                    spawn_dust(l.x, l.y, 4, 0xe9d9c4);
                }
                else
                {
                    l.y = ny;
                }
            }
            else if (l.state == Lemming::digging)
            {
                any_digging = true;
                l.anim += dt * 15.0f;
                const bool removed = carve_disk(l.x, l.y + 3.6f, kDigRadius);
                if (removed && hashf(l.x, l.y + anim_time_ * 40.0f) < 0.55f)
                    spawn_dirt(l.x + (hashf(anim_time_, l.y) - 0.5f) * 6.0f, l.y + 2.0f, 2, 1.0f);
                if (soil_below(l.x, l.y))
                {
                    l.y += kDigSpeed * dt;
                }
                else
                {
                    // Punch cleanly through the last crust so followers always fall through.
                    carve_disk(l.x, l.y + 4.5f, kDigRadius + 0.8f);
                    const int ix = static_cast<int>(std::floor(l.x));
                    const int iy = static_cast<int>(std::floor(l.y + 0.05f));
                    if (solid_at(ix, iy))
                    {
                        l.y = static_cast<float>(iy);
                        l.state = Lemming::walking;
                    }
                    else
                    {
                        l.state = Lemming::falling;
                        l.vy = 0.0f;
                        l.fall_start = l.y;
                    }
                }
            }
            else if (l.state == Lemming::blocker)
            {
                l.anim += dt * 2.4f;
            }
            else if (l.state == Lemming::building)
            {
                l.anim += dt * 10.0f;
                l.build_clock += dt;
                constexpr float kBrickTime = 0.11f;
                while (l.build_clock >= kBrickTime && l.build_left > 0)
                {
                    l.build_clock -= kBrickTime;
                    l.x += static_cast<float>(l.dir) * 2.7f;
                    l.y -= 1.45f;
                    add_bricks(l.x, l.y);
                    --l.build_left;
                    if (hashf(l.x, l.y) < 0.5f)
                        spawn_dust(l.x, l.y, 1, 0xe8c79f);
                }
                if (l.build_left <= 0)
                    l.state = Lemming::walking;
            }
            else if (l.state == Lemming::bashing)
            {
                any_digging = true;
                l.anim += dt * 15.0f;
                const float ax = l.x + static_cast<float>(l.dir) * 5.0f;
                const int x0 = static_cast<int>(std::floor(std::min(l.x + static_cast<float>(l.dir) * 4.0f, l.x + static_cast<float>(l.dir) * 11.0f)));
                const int x1 = static_cast<int>(std::floor(std::max(l.x + static_cast<float>(l.dir) * 4.0f, l.x + static_cast<float>(l.dir) * 11.0f)));
                if (any_diggable(x0, static_cast<int>(std::floor(l.y - 15.0f)), x1,
                                 static_cast<int>(std::floor(l.y - 2.0f))))
                {
                    carve_disk(ax, l.y - 9.0f, 8.4f);
                    l.x += static_cast<float>(l.dir) * 21.0f * dt;
                    if (hashf(l.y, anim_time_ * 40.0f) < 0.5f)
                        spawn_dirt(ax, l.y - 8.0f, 2, 1.0f);
                }
                else
                {
                    // Walk quickly toward a wall within reach instead of wasting the skill.
                    const int fx0 = static_cast<int>(std::floor(std::min(l.x + static_cast<float>(l.dir) * 12.0f, l.x + static_cast<float>(l.dir) * 44.0f)));
                    const int fx1 = static_cast<int>(std::floor(std::max(l.x + static_cast<float>(l.dir) * 12.0f, l.x + static_cast<float>(l.dir) * 44.0f)));
                    if (any_diggable(fx0, static_cast<int>(std::floor(l.y - 15.0f)), fx1,
                                     static_cast<int>(std::floor(l.y - 2.0f))))
                    {
                        l.x += static_cast<float>(l.dir) * 25.0f * dt;
                        if (!solid_at(static_cast<int>(std::floor(l.x)), static_cast<int>(std::floor(l.y + 0.05f))))
                        {
                            l.state = Lemming::falling;
                            l.vy = 0.0f;
                            l.fall_start = l.y;
                        }
                    }
                    else
                    {
                        l.state = Lemming::walking;
                    }
                }
            }
            else if (l.state == Lemming::mining)
            {
                any_digging = true;
                l.anim += dt * 14.0f;
                const float fx = l.x + static_cast<float>(l.dir) * 5.0f;
                const float fy = l.y + 2.0f;
                const int x0 = static_cast<int>(std::floor(fx - 3.0f));
                const int x1 = static_cast<int>(std::floor(fx + 3.0f));
                if (any_diggable(x0, static_cast<int>(std::floor(fy - 3.0f)), x1,
                                 static_cast<int>(std::floor(fy + 5.0f))))
                {
                    carve_disk(fx, fy, 6.5f);
                    l.x += static_cast<float>(l.dir) * 17.0f * dt;
                    l.y += 12.0f * dt;
                    if (hashf(l.y, anim_time_ * 40.0f) < 0.5f)
                        spawn_dirt(fx, fy, 2, 1.0f);
                }
                else
                {
                    // Punch cleanly through the last crust so followers always fall through.
                    carve_disk(l.x, l.y + 4.5f, kDigRadius + 0.8f);
                    const int ix = static_cast<int>(std::floor(l.x));
                    const int iy = static_cast<int>(std::floor(l.y + 0.05f));
                    if (solid_at(ix, iy))
                    {
                        l.y = static_cast<float>(iy);
                        l.state = Lemming::walking;
                    }
                    else
                    {
                        l.state = Lemming::falling;
                        l.vy = 0.0f;
                        l.fall_start = l.y;
                    }
                }
            }
            else if (l.state == Lemming::climbing)
            {
                l.anim += dt * 10.0f;
                l.y -= 26.0f * dt;
                if (l.y < 2.0f)
                {
                    l.y = 2.0f;
                    l.dir = -l.dir;
                    l.state = Lemming::walking;
                }
                else
                {
                    const int cx = static_cast<int>(std::floor(l.x + static_cast<float>(l.dir) * 4.5f));
                    const bool wall_ahead = solid_at(cx, static_cast<int>(std::floor(l.y - 11.0f))) ||
                                            solid_at(cx, static_cast<int>(std::floor(l.y - 5.0f)));
                    if (!wall_ahead)
                    {
                        l.x += static_cast<float>(l.dir) * 5.0f;
                        l.state = Lemming::walking;
                    }
                }
            }
            check_exit(l, feedback);
        }

        lemmings_.erase(
            std::remove_if(lemmings_.begin(), lemmings_.end(),
                           [](const Lemming &l) { return l.removed; }),
            lemmings_.end());

        if (any_digging)
        {
            dig_sound_timer_ -= dt;
            if (dig_sound_timer_ <= 0.0f)
            {
                dig_sound_timer_ = 0.17f;
                feedback.play(audio::Cue::erase, 0.9f + 0.2f * hashf(anim_time_, 3.0f),
                              (cursor_x_ / kWorldW - 0.5f) * 0.8f, 0.28f);
            }
        }
        else
        {
            dig_sound_timer_ = 0.0f;
        }

        ambient_timer_ -= dt;
        if (ambient_timer_ <= 0.0f)
        {
            ambient_timer_ = 0.12f;
            spawn_sparkle(exit_x_ + (hashf(anim_time_, 4.0f) - 0.5f) * 18.0f,
                          floor_y_ - 4.0f - hashf(anim_time_, 5.0f) * 10.0f, 1, 0xffe9a8);
        }

        bool active_non_blocker = false;
        for (const Lemming &l : lemmings_)
            if (!l.removed && l.state != Lemming::blocker)
                active_non_blocker = true;
        if (spawned_ >= def.total && (!active_non_blocker || lemmings_.empty()))
        {
            finish_level(saved_ >= def.required, feedback);
            return;
        }
        if (time_left_ <= 0.0f)
            finish_level(false, feedback);
    }

    // --------------------------------------------------------------- drawing
    void draw_heart(DrawList &L, float cx, float cy, float r, Color fill, float outline_w = 2.4f) const
    {
        const Color ink = col(0x241323);
        auto hearts = [&](float grow, Color c) {
            const float rr = r + grow;
            const float off = rr * 0.48f;
            L.circle(cx - off, cy - rr * 0.26f, rr * 0.56f, c);
            L.circle(cx + off, cy - rr * 0.26f, rr * 0.56f, c);
            const float side = rr * 1.34f;
            L.rotated_rect({cx - side * 0.5f, cy - rr * 0.08f, side, side}, side * 0.12f, kPi / 4.0f, c);
        };
        hearts(outline_w, ink);
        hearts(0.0f, fill);
        L.circle(cx - r * 0.52f, cy - r * 0.44f, r * 0.20f, col(0xffffff, 0.55f));
    }

    void draw_sky_fx(DrawList &L) const
    {
        const float t = anim_time_;
        const lemmings::Theme th = theme_;
        auto garland = [&](float x0, float x1, float y_top, float sag, int count, int seed) {
            static constexpr std::uint32_t kBulbs[] = {0xff5d73, 0xffd166, 0x6ee7ff, 0x9bff7a,
                                                       0xff9de2, 0xffa64d};
            const int segs = 28;
            float prev_x = vx(x0);
            float prev_y = vy(y_top);
            for (int i = 1; i <= segs; ++i)
            {
                const float u = static_cast<float>(i) / static_cast<float>(segs);
                const float lx = x0 + (x1 - x0) * u;
                const float ly = y_top + sag * std::sin(kPi * u) + std::sin(t * 1.2f + i * 0.5f + seed) * 0.7f;
                const float nx = vx(lx);
                const float ny = vy(ly);
                L.line(prev_x, prev_y, nx, ny, 3.2f, col(0x1a1428));
                L.line(prev_x, prev_y, nx, ny, 1.4f, col(0x8f97c8));
                prev_x = nx;
                prev_y = ny;
            }
            for (int k = 0; k < count; ++k)
            {
                const float u = (static_cast<float>(k) + 0.5f) / static_cast<float>(count);
                const float lx = x0 + (x1 - x0) * u;
                const float ly = y_top + sag * std::sin(kPi * u) + 1.6f +
                                 std::sin(t * 1.2f + k * 1.1f + seed) * 0.5f;
                const float pulse = 0.55f + 0.45f * std::sin(t * 3.2f + k * 1.9f + seed);
                const Color c = col(kBulbs[(k + seed) % 6]);
                const float sx = vx(lx);
                const float sy = vy(ly);
                L.glow({sx - 26.0f, sy - 26.0f, 52.0f, 52.0f}, 26.0f, 18.0f, c.with_alpha(0.18f + 0.22f * pulse));
                L.circle(sx, sy, 5.6f, col(0x1a1428));
                L.circle(sx, sy, 4.2f, c.with_alpha(0.75f + 0.25f * pulse));
                L.circle(sx - 1.2f, sy - 1.2f, 1.5f, col(0xffffff, 0.6f));
            }
        };
        auto ladder = [&](float x0, float y0, float x1, float y1, float side) {
            const float dx = x1 - x0, dy = y1 - y0;
            const float len = std::sqrt(dx * dx + dy * dy);
            const float nx = -dy / len * side, ny = dx / len * side;
            for (float off : {-3.6f, 3.6f})
            {
                L.line(vx(x0 + nx * off), vy(y0 + ny * off), vx(x1 + nx * off), vy(y1 + ny * off), 6.4f, col(0x1a1428));
                L.line(vx(x0 + nx * off), vy(y0 + ny * off), vx(x1 + nx * off), vy(y1 + ny * off), 3.6f, col(0xc98d52));
                L.line(vx(x0 + nx * off), vy(y0 + ny * off), vx(x1 + nx * off), vy(y1 + ny * off), 1.2f, col(0xe9b877, 0.8f));
            }
            const int rungs = static_cast<int>(len / 9.0f);
            for (int i = 1; i < rungs; ++i)
            {
                const float u = static_cast<float>(i) / static_cast<float>(rungs);
                const float rx = x0 + dx * u, ry = y0 + dy * u;
                L.line(vx(rx + nx * -3.6f), vy(ry + ny * -3.6f), vx(rx + nx * 3.6f), vy(ry + ny * 3.6f), 5.0f, col(0x1a1428));
                L.line(vx(rx + nx * -3.6f), vy(ry + ny * -3.6f), vx(rx + nx * 3.6f), vy(ry + ny * 3.6f), 2.6f, col(0xb57945));
            }
        };
        auto stars = [&](int count, float y0, float y1, int seed, float alpha) {
            for (int i = 0; i < count; ++i)
            {
                const float bx = 54.0f + hashf(static_cast<float>(i), static_cast<float>(seed)) * 532.0f;
                const float by = y0 + hashf(static_cast<float>(i), static_cast<float>(seed + 1)) * (y1 - y0);
                const float tw = 0.3f + 0.7f * (0.5f + 0.5f * std::sin(t * (1.4f + hashf(i, 3.0f) * 2.0f) + hashf(i, 4.0f) * 6.28f));
                const float size = 1.5f + hashf(i, 5.0f) * 2.0f;
                L.circle(vx(bx), vy(by), size, col(0xfff8e0, (0.2f + 0.6f * tw) * alpha));
                if (i % 6 == 0)
                {
                    L.line(vx(bx) - size * 2.4f, vy(by), vx(bx) + size * 2.4f, vy(by), 1.3f, col(0xffffff, (0.2f + 0.4f * tw) * alpha));
                    L.line(vx(bx), vy(by) - size * 2.4f, vx(bx), vy(by) + size * 2.4f, 1.3f, col(0xffffff, (0.2f + 0.4f * tw) * alpha));
                }
            }
        };

        if (th == lemmings::Theme::Sunset)
        {
            const float pulse = 0.5f + 0.5f * std::sin(t * 0.9f);
            L.glow({vx(478.0f) - 190.0f, vy(96.0f) - 190.0f, 380.0f, 380.0f}, 190.0f, 100.0f,
                   col(0xffb46e, 0.20f + 0.06f * pulse));
            for (int i = 0; i < 26; ++i)
            {
                const float bx = 108.0f + hashf(static_cast<float>(i), 1.0f) * 440.0f;
                const float by = 8.0f + hashf(static_cast<float>(i), 2.0f) * 88.0f;
                if (std::abs(bx - 478.0f) < 36.0f && std::abs(by - 96.0f) < 36.0f)
                    continue;
                const float tw = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(t * (1.4f + hashf(i, 3.0f) * 2.0f) + hashf(i, 4.0f) * 6.28f));
                const float size = 1.6f + hashf(i, 5.0f) * 2.2f;
                L.circle(vx(bx), vy(by), size, col(0xfff8e0, 0.25f + 0.6f * tw));
            }
            for (int i = 0; i < 4; ++i)
            {
                const float bx = 160.0f + std::fmod(t * (7.0f + i * 1.3f) + i * 63.0f, 360.0f);
                const float by = 42.0f + i * 9.0f + std::sin(t * 0.8f + i * 1.7f) * 4.0f;
                const float wing = 6.0f + std::sin(t * 5.0f + i * 2.0f) * 2.4f;
                const float px = vx(bx), py = vy(by);
                L.line(px - 12.0f, py - wing, px, py, 2.4f, col(0x1b1433, 0.75f));
                L.line(px, py, px + 12.0f, py - wing, 2.4f, col(0x1b1433, 0.75f));
            }
        }
        else if (th == lemmings::Theme::Ice)
        {
            for (int i = 0; i < 3; ++i)
            {
                const float gx = 140.0f + i * 170.0f + std::sin(t * 0.25f + i) * 30.0f;
                L.glow({vx(gx) - 150.0f, vy(20.0f) - 60.0f, 300.0f, 260.0f}, 150.0f, 80.0f,
                       col(i == 1 ? 0x8b7dff : 0x5eead4, 0.09f + 0.03f * std::sin(t * 0.5f + i)));
            }
            for (int i = 0; i < 44; ++i)
            {
                const float fx = std::fmod(hashf(static_cast<float>(i), 11.0f) * 640.0f + t * (4.0f + hashf(i, 12.0f) * 9.0f), 640.0f);
                const float fy = std::fmod(hashf(static_cast<float>(i), 13.0f) * 300.0f + t * (12.0f + hashf(i, 14.0f) * 18.0f), 300.0f);
                const float size = 1.4f + hashf(i, 15.0f) * 2.0f;
                L.circle(vx(fx), vy(fy), size, col(0xeaf9ff, 0.3f + 0.5f * hashf(i, 16.0f)));
            }
            if (level_ == 1)
            {
                garland(70.0f, 430.0f, 28.0f, 13.0f, 9, 3);
                garland(474.0f, 584.0f, 30.0f, 9.0f, 4, 6);
            }
            else
            {
                garland(64.0f, spawn_x_ - 30.0f, 26.0f, 11.0f, 6, 3);
                garland(spawn_x_ + 30.0f, 578.0f, 26.0f, 11.0f, 8, 6);
            }
        }
        else if (th == lemmings::Theme::Dirt)
        {
            for (int i = 0; i < 22; ++i)
            {
                const float bx = 70.0f + hashf(static_cast<float>(i), 31.0f) * 500.0f + std::sin(t * 0.3f + i) * 16.0f;
                const float by = 26.0f + hashf(static_cast<float>(i), 32.0f) * 210.0f + std::cos(t * 0.24f + i * 1.4f) * 8.0f;
                if (world_.cell(static_cast<int>(bx), static_cast<int>(by)) != lemmings::Air)
                    continue;
                const float tw = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(t * (1.2f + hashf(i, 33.0f) * 1.5f) + i));
                const Color cc = (i % 3 == 0) ? col(0xffc46b) : (i % 3 == 1 ? col(0x9a8cff) : col(0x8fe7c0));
                L.circle(vx(bx), vy(by), 1.8f + hashf(i, 34.0f) * 1.6f, cc.with_alpha(0.3f + 0.65f * tw));
            }
        }
        else if (th == lemmings::Theme::Brick)
        {
            const float pulse = 0.5f + 0.5f * std::sin(t * 1.1f);
            L.glow({vx(512.0f) - 120.0f, vy(62.0f) - 120.0f, 240.0f, 240.0f}, 120.0f, 70.0f,
                   col(0xffe9a8, 0.12f + 0.05f * pulse));
            stars(24, 12.0f, 130.0f, 41, 1.0f);
            if (level_ == 3)
            {
                garland(60.0f, 420.0f, 26.0f, 15.0f, 11, 1);
                garland(474.0f, 584.0f, 30.0f, 10.0f, 5, 4);
                ladder(486.0f, 132.0f, 545.0f, 74.0f, 1.0f);
                ladder(486.0f, 132.0f, 545.0f, 184.0f, 1.0f);
                ladder(96.0f, 128.0f, 150.0f, 80.0f, 1.0f);
            }
            else
            {
                garland(64.0f, spawn_x_ - 30.0f, 24.0f, 11.0f, 6, 1);
                garland(spawn_x_ + 30.0f, 580.0f, 24.0f, 11.0f, 8, 4);
                ladder(500.0f, 130.0f, 552.0f, 76.0f, 1.0f);
                ladder(84.0f, 126.0f, 134.0f, 78.0f, 1.0f);
            }
        }
        else if (th == lemmings::Theme::Desert)
        {
            const float pulse = 0.5f + 0.5f * std::sin(t * 0.7f);
            L.glow({vx(470.0f) - 180.0f, vy(122.0f) - 180.0f, 360.0f, 360.0f}, 180.0f, 90.0f,
                   col(0xffd27a, 0.14f + 0.05f * pulse));
            // wind-blown sand streaks
            for (int i = 0; i < 16; ++i)
            {
                const float dir = (i % 2 == 0) ? 1.0f : -1.0f;
                const float bx = std::fmod(hashf(i, 61.0f) * 660.0f + dir * t * (20.0f + i * 2.0f) + 660.0f, 660.0f) - 10.0f;
                const float by = 36.0f + hashf(i, 62.0f) * 205.0f + std::sin(t * 0.8f + i) * 4.0f;
                if (world_.cell(static_cast<int>(bx), static_cast<int>(by)) != lemmings::Air)
                    continue;
                const float len = 12.0f + hashf(i, 63.0f) * 26.0f;
                L.line(vx(bx), vy(by), vx(bx + dir * len), vy(by - 2.0f), 2.2f, col(0xffe1a8, 0.16f + 0.12f * std::sin(t * 2.0f + i)));
            }
            stars(12, 14.0f, 90.0f, 65, 0.7f);
        }
        else if (th == lemmings::Theme::Sea)
        {
            // Light shafts from the surface.
            for (int i = 0; i < 4; ++i)
            {
                const float gx = 150.0f + i * 130.0f + std::sin(t * 0.3f + i) * 22.0f;
                L.glow({vx(gx) - 90.0f, vy(10.0f) - 30.0f, 180.0f, 380.0f}, 90.0f, 70.0f,
                       col(0x7fe8f0, 0.07f + 0.02f * std::sin(t * 0.5f + i)));
            }
            // Rising bubbles.
            for (int i = 0; i < 34; ++i)
            {
                const float bx = 54.0f + hashf(i, 71.0f) * 530.0f + std::sin(t * 0.8f + i * 1.3f) * 7.0f;
                const float phase = std::fmod(hashf(i, 72.0f) * 300.0f + t * (10.0f + 12.0f * hashf(i, 73.0f)), 300.0f);
                const float by = 292.0f - phase;
                if (world_.cell(static_cast<int>(bx), static_cast<int>(by)) != lemmings::Air)
                    continue;
                const float r = 2.6f + hashf(i, 74.0f) * 4.0f;
                L.circle(vx(bx), vy(by), r, col(0xbff6ff, 0.10f));
                L.ring(vx(bx), vy(by), r, 1.6f, col(0xd8fbff, 0.38f));
                L.circle(vx(bx) - r * 0.35f, vy(by) - r * 0.35f, r * 0.25f, col(0xffffff, 0.55f));
            }
            // A few fish silhouettes.
            for (int i = 0; i < 5; ++i)
            {
                const float dir = (i % 2 == 0) ? 1.0f : -1.0f;
                const float fx = 80.0f + std::fmod(hashf(i, 75.0f) * 480.0f + dir * t * (7.0f + i * 1.6f) + 600.0f, 600.0f) - 30.0f;
                const float fy = 46.0f + i * 32.0f + std::sin(t * 1.4f + i) * 6.0f;
                if (world_.cell(static_cast<int>(fx), static_cast<int>(fy)) != lemmings::Air)
                    continue;
                const float px = vx(fx), py = vy(fy);
                L.circle(px, py, 9.0f, col(0x0e3a5a, 0.55f));
                L.triangle({px - dir * 20.0f - 8.0f, py - 7.0f, 16.0f, 14.0f}, col(0x0e3a5a, 0.55f), 0.0f, dir > 0 ? -kPi * 0.5f : kPi * 0.5f);
                L.circle(px + dir * 3.0f, py - 2.0f, 1.6f, col(0xbfeaff, 0.7f));
            }
        }
        else if (th == lemmings::Theme::Mountain)
        {
            const float pulse = 0.5f + 0.5f * std::sin(t * 0.8f);
            L.glow({vx(505.0f) - 150.0f, vy(68.0f) - 150.0f, 300.0f, 300.0f}, 150.0f, 80.0f,
                   col(0xfff4d0, 0.16f + 0.05f * pulse));
            // Soft drifting clouds.
            for (int i = 0; i < 3; ++i)
            {
                const float cx = 100.0f + std::fmod(hashf(i, 81.0f) * 450.0f + t * (4.0f + i * 1.5f) + 600.0f, 600.0f);
                const float cy = 34.0f + i * 24.0f + std::sin(t * 0.5f + i) * 3.0f;
                L.circle(vx(cx), vy(cy), 22.0f, col(0xffffff, 0.20f));
                L.circle(vx(cx - 20.0f), vy(cy + 4.0f), 16.0f, col(0xffffff, 0.16f));
                L.circle(vx(cx + 22.0f), vy(cy + 5.0f), 18.0f, col(0xffffff, 0.14f));
            }
            // Snow flurries.
            for (int i = 0; i < 40; ++i)
            {
                const float fx = std::fmod(hashf(i, 82.0f) * 640.0f + t * (3.0f + hashf(i, 83.0f) * 7.0f), 640.0f);
                const float fy = std::fmod(hashf(i, 84.0f) * 300.0f + t * (10.0f + hashf(i, 85.0f) * 15.0f), 300.0f);
                L.circle(vx(fx), vy(fy), 1.4f + hashf(i, 86.0f) * 2.0f, col(0xffffff, 0.35f + 0.4f * hashf(i, 87.0f)));
            }
            for (int i = 0; i < 3; ++i)
            {
                const float bx = 140.0f + std::fmod(t * (6.0f + i) + i * 80.0f, 360.0f);
                const float by = 34.0f + i * 11.0f + std::sin(t * 0.8f + i) * 4.0f;
                const float wing = 5.0f + std::sin(t * 5.0f + i) * 2.0f;
                L.line(vx(bx) - 10.0f, vy(by) - wing, vx(bx), vy(by), 2.2f, col(0x24405c, 0.7f));
                L.line(vx(bx), vy(by), vx(bx) + 10.0f, vy(by) - wing, 2.2f, col(0x24405c, 0.7f));
            }
        }
        else // Jungle
        {
            for (int i = 0; i < 3; ++i)
            {
                const float gx = 160.0f + i * 150.0f + std::sin(t * 0.25f + i) * 30.0f;
                L.glow({vx(gx) - 90.0f, vy(0.0f) - 20.0f, 180.0f, 360.0f}, 90.0f, 70.0f,
                       col(0xfff2a8, 0.08f + 0.03f * std::sin(t * 0.4f + i)));
            }
            // Glowing spores.
            for (int i = 0; i < 24; ++i)
            {
                const float bx = 60.0f + hashf(i, 91.0f) * 520.0f + std::sin(t * 0.35f + i) * 14.0f;
                const float by = 24.0f + hashf(i, 92.0f) * 230.0f + std::cos(t * 0.28f + i * 1.3f) * 8.0f;
                if (world_.cell(static_cast<int>(bx), static_cast<int>(by)) != lemmings::Air)
                    continue;
                const float tw = 0.3f + 0.7f * (0.5f + 0.5f * std::sin(t * (1.3f + hashf(i, 93.0f)) + i));
                if (i % 4 == 0)
                    L.glow({vx(bx) - 20.0f, vy(by) - 20.0f, 40.0f, 40.0f}, 20.0f, 14.0f, col(0xe8ff8a, 0.15f * tw));
                L.circle(vx(bx), vy(by), 1.8f + hashf(i, 94.0f) * 1.6f, col(0xf4ff9a, 0.25f + 0.65f * tw));
            }
            // Drifting leaves.
            for (int i = 0; i < 12; ++i)
            {
                const float fx = 60.0f + std::fmod(hashf(i, 95.0f) * 520.0f + std::sin(t * 0.5f + i) * 24.0f + t * 6.0f, 520.0f);
                const float fy = std::fmod(hashf(i, 96.0f) * 300.0f + t * (9.0f + i * 0.8f), 300.0f);
                if (world_.cell(static_cast<int>(fx), static_cast<int>(fy)) != lemmings::Air)
                    continue;
                L.rotated_rect({vx(fx) - 4.0f, vy(fy) - 7.0f, 8.0f, 14.0f}, 4.0f, t * (1.2f + i * 0.2f) + i, col(i % 2 ? 0xa8e85a : 0xf2d86a, 0.75f));
            }
        }
    }

    void draw_scenery(DrawList &L) const
    {
        const float t = anim_time_;
        const lemmings::Theme th = theme_;
        const Color ink = col(0x1a1428);
        // Lava pit hazard.
        {
            int pit0 = 0, pit1 = 0;
            if (def_.layout == 5)
            {
                pit0 = static_cast<int>(def_.p[7]);
                pit1 = static_cast<int>(def_.p[8]);
            }
            else if (def_.layout == 6)
            {
                pit0 = static_cast<int>(def_.p[6]);
                pit1 = static_cast<int>(def_.p[7]);
            }
            if (pit1 > pit0)
            {
                const Rect lava{vx(static_cast<float>(pit0)), vy(floor_y_ - 2.0f),
                                (pit1 - pit0) * kScale, (302.0f - (floor_y_ - 2.0f)) * kScale};
                L.glow({lava.x - 26.0f, lava.y - 30.0f, lava.w + 52.0f, 120.0f}, 24.0f, 30.0f,
                       col(0xff5a1f, 0.30f));
                L.gradient_rect(lava, 0.0f, col(0xffc857, 0.96f), col(0xff4d1f, 0.96f));
                L.gradient_rect({lava.x, lava.y + lava.h * 0.45f, lava.w, lava.h * 0.55f}, 0.0f,
                                col(0xff4d1f, 0.0f), col(0x8f1b0c, 0.85f));
                const float wob = std::sin(t * 3.0f) * 2.0f;
                L.line(lava.x + 3.0f, lava.y + wob, lava.x + lava.w - 3.0f, lava.y - wob, 3.0f,
                       col(0xfff3c4, 0.85f));
                for (int i = 0; i < 4; ++i)
                {
                    const float ph = std::fmod(t * (0.9f + i * 0.17f) + i * 0.27f, 1.0f);
                    const float bx = lava.x + lava.w * (0.16f + i * 0.22f) + std::sin(t * 2.0f + i) * 5.0f;
                    const float by = lava.y + lava.h * (0.9f - ph * 0.55f);
                    L.circle(bx, by, 3.5f + i * 0.7f, col(0xffe08a, 0.35f + 0.4f * (1.0f - ph)));
                }
            }
        }

        // Icicles on ice / mountain levels (check the terrain is still intact).
        for (const Icicle &ic : icicles_)
        {
            if (world_.cell(ic.x, ic.solid_row) == lemmings::Air ||
                world_.cell(ic.x, ic.solid_row + 1) != lemmings::Air)
                continue;
            const float sxv = vx(static_cast<float>(ic.x) + 0.5f);
            const float syv = vy(static_cast<float>(ic.solid_row + 1));
            const float len = ic.len * kScale;
            const float w = ic.w;
            const float wob = std::sin(t * 1.5f + ic.phase) * 2.0f;
            const float out[6] = {sxv - w - 2.0f, syv - 1.0f, sxv + w + 2.0f, syv - 1.0f,
                                  sxv + wob, syv + len + 3.0f};
            L.polygon(out, 3, col(0x0d1f3d, 0.55f));
            const float xy[6] = {sxv - w, syv, sxv + w, syv, sxv + wob, syv + len};
            L.polygon(xy, 3, col(0xd4f2ff, 0.97f));
            const float shade[6] = {sxv, syv, sxv + w, syv, sxv + wob, syv + len};
            L.polygon(shade, 3, col(0x86c7e8, 0.5f));
            L.line(sxv - w * 0.35f, syv + 2.0f, sxv + wob, syv + len * 0.9f, 1.8f, col(0xffffff, 0.9f));
        }

        // Flowers, cacti, corals and alpine pines on top surfaces.
        for (const Flower &f : flowers_)
        {
            const int ix = static_cast<int>(f.x);
            const int iy = static_cast<int>(f.base_y);
            if (world_.cell(ix, iy) == lemmings::Air || world_.cell(ix, iy - 1) != lemmings::Air)
                continue;
            const float sx = vx(f.x);
            const float sy = vy(f.base_y);
            if (f.kind == 1)
            {
                // Alpine pine with snow cap.
                const float hgt = 34.0f + (f.sway - 3.14f) * 3.0f;
                L.line(sx, sy, sx, sy - hgt * 0.25f, 6.0f, ink);
                L.line(sx, sy, sx, sy - hgt * 0.25f, 3.2f, col(0x6b4a32));
                for (int k = 0; k < 3; ++k)
                {
                    const float top_y = sy - hgt + k * hgt * 0.24f;
                    const float half_w = 7.0f + k * 4.5f;
                    const float h = hgt * 0.36f;
                    L.triangle({sx - half_w - 1.2f, top_y - 1.0f, half_w * 2.0f + 2.4f, h + 2.0f},
                               ink, 0.0f, 0.0f);
                    L.triangle({sx - half_w, top_y, half_w * 2.0f, h}, col(k == 2 ? 0x2f7a52 : 0x256646), 0.0f, 0.0f);
                    if (k == 0)
                        L.triangle({sx - half_w * 0.55f, top_y, half_w * 1.1f, h * 0.55f}, col(0xf4fbff), 0.0f, 0.0f);
                }
            }
            else if (f.kind == 2)
            {
                // Desert cactus.
                const float hgt = 26.0f + (f.sway - 3.14f) * 2.5f;
                L.rounded_rect({sx - 5.5f - 1.8f, sy - hgt - 1.8f, 11.0f + 3.6f, hgt + 3.6f}, 5.5f, ink);
                L.rounded_rect({sx - 5.5f, sy - hgt, 11.0f, hgt}, 5.0f, col(0x3f9a58));
                L.rounded_rect({sx - 11.0f - 1.8f, sy - hgt * 0.7f - 1.8f, 8.0f + 3.6f, hgt * 0.42f + 3.6f}, 4.0f, ink);
                L.rounded_rect({sx - 11.0f, sy - hgt * 0.7f, 8.0f, hgt * 0.42f}, 3.6f, col(0x368a4d));
                L.rounded_rect({sx + 3.0f - 1.8f, sy - hgt * 0.58f - 1.8f, 8.0f + 3.6f, hgt * 0.34f + 3.6f}, 4.0f, ink);
                L.rounded_rect({sx + 3.0f, sy - hgt * 0.58f, 8.0f, hgt * 0.34f}, 3.6f, col(0x368a4d));
                L.circle(sx, sy - hgt - 2.0f, 3.0f, col(f.hex));
                L.circle(sx, sy - hgt - 2.0f, 1.4f, col(0xfff3c4));
            }
            else if (f.kind == 3)
            {
                // Coral sprig / sea fan.
                const float hgt = 26.0f + (f.sway - 3.14f) * 3.0f;
                const float sway = std::sin(t * 1.2f + f.sway) * 3.0f;
                for (int k = -1; k <= 1; ++k)
                {
                    const float ex = sx + k * 8.0f + sway * (k == 0 ? 1.0f : 0.5f);
                    const float ey = sy - hgt * (k == 0 ? 1.0f : 0.78f);
                    L.line(sx, sy, ex, ey, 5.0f, ink);
                    L.line(sx, sy, ex, ey, 2.8f, col(k == 0 ? f.hex : 0x4fb8b0));
                    L.circle(ex, ey, 4.6f, ink);
                    L.circle(ex, ey, 3.2f, col(f.hex));
                    L.circle(ex - 1.0f, ey - 1.0f, 1.2f, col(0xffffff, 0.6f));
                }
            }
            else
            {
                // Classic flower.
                const float sway = std::sin(t * 1.4f + f.sway) * 3.0f;
                const float top_y = sy - 24.0f;
                L.line(sx, sy, sx + sway, top_y, 2.6f, col(0x2f7d47));
                L.circle(sx + sway * 0.5f - 4.0f, sy - 9.0f, 4.0f, col(0x55c25b));
                L.circle(sx + sway * 0.6f + 4.0f, sy - 15.0f, 3.6f, col(0x74d96a));
                const float hx = sx + sway;
                const Color petal = col(f.hex);
                for (int k = 0; k < 5; ++k)
                {
                    const float a = static_cast<float>(k) * 6.28318f / 5.0f + t * 0.3f + f.sway;
                    L.circle(hx + std::cos(a) * 5.4f, top_y + std::sin(a) * 5.4f, 4.2f, petal);
                }
                L.circle(hx, top_y, 3.2f, col(0xffd85e));
            }
        }

        // Vines, kelp and dry roots hanging from undersides.
        for (const Vine &v : vines_)
        {
            const int ix = static_cast<int>(v.x);
            if (ix < 2 || ix >= lemmings::kWorldW - 2)
                continue;
            if (world_.cell(ix, v.row) == lemmings::Air || world_.cell(ix, v.row + 1) != lemmings::Air)
                continue;
            float px = v.x;
            float py = static_cast<float>(v.row + 1) - 0.2f;
            const float sway = std::sin(t * 0.9f + v.phase) * 0.12f;
            const int segs = 6;
            const bool kelp = th == lemmings::Theme::Sea;
            const bool dry = th == lemmings::Theme::Desert;
            const bool lush = th == lemmings::Theme::Jungle;
            for (int seg = 0; seg < segs; ++seg)
            {
                const float nx = px + (std::sin(t * 0.7f + v.phase + seg * 0.6f) * 0.7f + sway * 6.0f) /
                                          static_cast<float>(segs) * 4.0f;
                const float ny = py + v.length / static_cast<float>(segs);
                const float thick = (lush ? 4.8f : kelp ? 4.4f : dry ? 3.0f : 4.2f) - seg * 0.3f;
                Color dark = lush ? col(0x1d5a2f) : kelp ? col(0x0f5a5e) : dry ? col(0x5b3a22) : col(0x1d3f2f);
                Color mid = lush ? col(0x4fae4f) : kelp ? col(0x2fb8a8) : dry ? col(0x9a6a3a) : col(0x3f8a56);
                Color lite = lush ? col(0x77d264) : kelp ? col(0x6fe7d0) : dry ? col(0xc49a5a) : col(0x56ad62);
                L.line(vx(px), vy(py), vx(nx), vy(ny), thick * 0.6f + 1.6f, dark);
                L.line(vx(px), vy(py), vx(nx), vy(ny), thick * 0.6f, (seg % 2 == 0) ? mid : lite);
                if (seg >= 1 && (seg + static_cast<int>(v.phase * 10.0f)) % 2 == 0)
                {
                    if (dry)
                        L.circle(vx(nx) + 6.0f, vy(ny), 3.0f, col(0xb5854a));
                    else if (kelp)
                    {
                        L.rotated_rect({vx(nx) - 4.0f, vy(ny) - 9.0f, 8.0f, 18.0f}, 4.0f, 0.5f * std::sin(t + seg), col(0x3fc8b4));
                        L.circle(vx(nx) + 5.0f, vy(ny) - 4.0f, 2.4f, col(0xbffbf0, 0.7f));
                    }
                    else
                    {
                        L.circle(vx(nx) + 7.0f, vy(ny), 4.4f, dark);
                        L.circle(vx(nx) + 7.0f, vy(ny), 3.0f, lite);
                    }
                }
                px = nx;
                py = ny;
            }
        }

        if (th == lemmings::Theme::Sunset)
        {
            static constexpr Crystal kCrystals[] = {
                {96.0f, 232.0f, 13.0f, 0.35f, 0.3f, true},  {97.0f, 221.0f, 8.0f, -0.2f, 1.7f, true},
                {96.0f, 120.0f, 10.0f, 0.25f, 2.2f, true},  {559.0f, 236.0f, 12.0f, 2.8f, 0.8f, false},
                {558.0f, 224.0f, 8.0f, 3.4f, 2.9f, false},  {559.0f, 86.0f, 11.0f, 2.85f, 1.2f, false},
            };
            for (const Crystal &c : kCrystals)
            {
                const float glow = 0.55f + 0.45f * std::sin(t * 2.1f + c.phase);
                const float sx = vx(c.x);
                const float sy = vy(c.y);
                L.glow({sx - 40.0f, sy - 40.0f, 80.0f, 80.0f}, 40.0f, 26.0f, col(0x7ee8ff, 0.22f + 0.16f * glow));
                const float h = c.size * kScale;
                const float w = c.size * kScale * 0.34f;
                const float ca = std::cos(c.angle), sa = std::sin(c.angle);
                const float tip_x = sx + ca * h;
                const float tip_y = sy - std::abs(ca) * h * 0.2f + sa * h;
                const float perp_x = -sa * w, perp_y = -ca * w;
                const float xy1[6] = {sx - perp_x, sy - perp_y, sx + perp_x * 0.9f, sy + perp_y * 0.9f, tip_x, tip_y};
                L.polygon(xy1, 3, col(0x39a6d9, 0.92f));
                const float xy2[6] = {sx, sy, sx + perp_x * 0.9f, sy + perp_y * 0.9f, tip_x, tip_y};
                L.polygon(xy2, 3, col(0x9cf1ff, 0.92f));
                L.line(sx, sy, tip_x, tip_y, 1.6f, col(0xe8fdff, 0.65f + 0.3f * glow));
            }
        }
        else if (th == lemmings::Theme::Dirt || th == lemmings::Theme::Brick)
        {
            if (th == lemmings::Theme::Dirt)
            {
                // Wooden scaffold in the upper-left.
                const float wx = 68.0f, wy = 76.0f;
                L.rounded_rect({vx(wx) - 4.0f, vy(wy) - 4.0f, vx(66.0f) + 8.0f, vy(7.0f) + 8.0f}, 4.0f, col(0x1a1428));
                L.gradient_rect({vx(wx), vy(wy), vx(66.0f), vy(7.0f)}, 3.0f, col(0x7fb8f0), col(0x3c62b8));
                for (float px : {wx + 3.0f, wx + 58.0f})
                {
                    L.line(vx(px), vy(wy + 7.0f), vx(px), vy(wy + 24.0f), 5.0f, ink);
                    L.line(vx(px), vy(wy + 7.0f), vx(px), vy(wy + 24.0f), 2.8f, col(0x9a6a3a));
                }
            }
            // Torches flanking the exit arch.
            for (float side : {-1.0f, 1.0f})
            {
                const float tx = exit_x_ + side * 36.0f;
                const float ty = floor_y_;
                if (tx < 56.0f || tx > 584.0f)
                    continue;
                L.line(vx(tx), vy(ty), vx(tx), vy(ty - 22.0f), 5.0f, ink);
                L.line(vx(tx), vy(ty), vx(tx), vy(ty - 22.0f), 2.8f, col(0x8a5a35));
                const float fl = 0.75f + 0.25f * std::sin(t * 9.0f + side);
                L.glow({vx(tx) - 40.0f, vy(ty - 26.0f) - 40.0f, 80.0f, 80.0f}, 40.0f, 26.0f, col(0xffa64d, 0.3f * fl));
                L.circle(vx(tx), vy(ty - 26.0f), 7.0f * fl, col(0xff8a3d));
                L.circle(vx(tx), vy(ty - 27.5f), 4.2f * fl, col(0xffe08a));
            }
        }
        // Ambient fireflies for sunset/dirt/jungle/desert.
        if (th == lemmings::Theme::Sunset || th == lemmings::Theme::Dirt || th == lemmings::Theme::Jungle || th == lemmings::Theme::Desert)
        {
            for (int i = 0; i < 22; ++i)
            {
                const float base_x = 56.0f + hashf(static_cast<float>(i), 21.0f) * 528.0f;
                const float base_y = 20.0f + hashf(static_cast<float>(i), 23.0f) * 250.0f;
                const float px = base_x + std::sin(t * (0.25f + hashf(i, 25.0f) * 0.3f) + i * 1.3f) * 14.0f;
                const float py = base_y + std::cos(t * (0.2f + hashf(i, 26.0f) * 0.25f) + i * 0.7f) * 7.0f;
                if (world_.cell(static_cast<int>(px), static_cast<int>(py)) != lemmings::Air)
                    continue;
                const float tw = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(t * (1.2f + hashf(i, 27.0f) * 1.6f) + i * 2.1f));
                const float size = 1.8f + hashf(i, 28.0f) * 2.0f;
                const Color cc = th == lemmings::Theme::Desert ? col(0xffe1a0)
                               : th == lemmings::Theme::Jungle ? col(0xe8ff8a)
                               : (i % 4 == 0) ? col(0x9ff4ff) : col(0xffe9a8);
                if (i % 3 == 0)
                    L.glow({vx(px) - 22.0f, vy(py) - 22.0f, 44.0f, 44.0f}, 22.0f, 16.0f, cc.with_alpha(0.14f * tw));
                L.circle(vx(px), vy(py), size, cc.with_alpha(0.25f + 0.65f * tw));
            }
        }
    }

    void draw_hatch(DrawList &L) const
    {
        const float cx = vx(spawn_x_);
        const float oy = (spawn_y_ - 76.0f) * kScale;
        const float bob = std::sin(anim_time_ * 2.2f) * 2.0f;
        const float pulse = hatch_pulse_;
        const Color ink = col(0x1a1428);
        std::uint32_t c_even = 0xe85d5d;
        std::uint32_t c_shade = 0xbd3f4b;
        std::uint32_t c_odd = 0xfff0d2;
        std::uint32_t c_odd_shade = 0xe6cba6;
        if (theme_ == lemmings::Theme::Ice)
        {
            c_even = 0x5fc4ef;
            c_shade = 0x2f83b8;
            c_odd = 0xf2fcff;
            c_odd_shade = 0xb9dcf0;
        }
        else if (theme_ == lemmings::Theme::Dirt)
        {
            c_even = 0xb56b3d;
            c_shade = 0x7a4224;
            c_odd = 0xf5e3bd;
            c_odd_shade = 0xc9ae82;
        }
        else if (theme_ == lemmings::Theme::Brick)
        {
            c_even = 0x8c86ba;
            c_shade = 0x56508a;
            c_odd = 0xe3bd78;
            c_odd_shade = 0x9a7a45;
        }
        else if (theme_ == lemmings::Theme::Desert)
        {
            c_even = 0xd98a4a;
            c_shade = 0x8f4f2a;
            c_odd = 0xffe2b0;
            c_odd_shade = 0xcaa06a;
        }
        else if (theme_ == lemmings::Theme::Sea)
        {
            c_even = 0x2fb8b0;
            c_shade = 0x15706e;
            c_odd = 0xe8fff8;
            c_odd_shade = 0xa7d8d4;
        }
        else if (theme_ == lemmings::Theme::Mountain)
        {
            c_even = 0x6fa8d8;
            c_shade = 0x3d6fa0;
            c_odd = 0xf4fbff;
            c_odd_shade = 0xb8d4e8;
        }
        else if (theme_ == lemmings::Theme::Jungle)
        {
            c_even = 0x4f9a4a;
            c_shade = 0x2a6236;
            c_odd = 0xffe58a;
            c_odd_shade = 0xc9a84a;
        }
        // Warm light pooling under the hatch.
        L.glow({cx - 190.0f, vy(56.0f) + oy - 60.0f, 380.0f, 330.0f}, 170.0f, 70.0f,
               col(0xffc46b, 0.22f + 0.22f * pulse));
        // Two chains from the top of the frame.
        for (float dx : {-34.0f, 34.0f})
        {
            L.line(cx + dx, kWorldTop, cx + dx, 168.0f + oy + bob, 6.0f, ink);
            L.line(cx + dx, kWorldTop, cx + dx, 168.0f + oy + bob, 3.0f, col(0x8b7a5c));
            for (int k = 0; k < 4; ++k)
                L.circle(cx + dx, kWorldTop + 12.0f + k * 18.0f + oy * 0.5f, 3.6f, col(0xc8ad6d));
        }
        // Striped awning roof (5 panels + scalloped hem).
        const float roof_w = 112.0f;
        const float panel_w = roof_w / 5.0f;
        const float roof_y = 164.0f + oy + bob;
        L.rounded_rect({cx - roof_w * 0.5f - 4.0f, roof_y - 4.0f, roof_w + 8.0f, 44.0f}, 15.0f, ink);
        for (int i = 0; i < 5; ++i)
        {
            const float px = cx - roof_w * 0.5f + i * panel_w;
            const Color c = col((i % 2 == 0) ? c_even : c_odd);
            const Color shade = col((i % 2 == 0) ? c_shade : c_odd_shade);
            L.gradient_rect({px + 1.0f, roof_y, panel_w - 2.0f, 34.0f}, 5.0f, c, shade);
            L.circle(px + panel_w * 0.5f, roof_y + 35.0f, panel_w * 0.5f - 0.5f, c);
            L.circle(px + panel_w * 0.5f, roof_y + 37.0f, panel_w * 0.5f - 3.0f, shade.with_alpha(0.45f));
        }
        L.circle(cx, roof_y - 4.0f, 7.0f, col(0xffd166));
        L.circle(cx, roof_y - 4.0f, 3.6f, col(0xfff3c4));
        // Bronze body with golden trim.
        const Rect body{cx - 46.0f, 208.0f + oy + bob * 0.35f, 92.0f, 106.0f};
        L.rounded_rect({body.x - 4.0f, body.y - 4.0f, body.w + 8.0f, body.h + 8.0f}, 18.0f, ink);
        L.gradient_rect(body, 15.0f, col(0x454368), col(0x1e1d33));
        L.bordered_rect(body, 15.0f, Color{0, 0, 0, 0}, 3.0f, col(0xcda45e));
        L.rounded_rect({body.x + 8.0f, body.y + 8.0f, 10.0f, 5.0f}, 2.5f, col(0x6c6998, 0.55f));
        for (float dx : {-32.0f, 32.0f})
            for (float dy : {16.0f, 88.0f})
                L.circle(cx + dx, body.y + dy, 3.2f, col(0xe2bd78));
        // Sign plate.
        L.rounded_rect({cx - 25.0f, body.y + 11.0f, 50.0f, 22.0f}, 6.0f, col(0xb8843e));
        L.rounded_rect({cx - 23.0f, body.y + 13.0f, 46.0f, 18.0f}, 5.0f, col(0xffd98a));
        ui::text(L, fonts_.pixel, "IN", cx, body.y + 27.0f, 11.0f, col(0x3a2a38), gfx::Align::center);
        // Glowing doorway.
        const float dy = body.y + 76.0f;
        L.circle(cx, dy, 30.0f, ink);
        L.circle(cx, dy, 27.0f, col(0xcda45e));
        L.circle(cx, dy, 23.0f, col(0xffb44f));
        L.circle(cx, dy, 18.0f, mix(col(0xffd27a), col(0xfff6d2), 0.35f + 0.45f * pulse));
        L.glow({cx - 70.0f, dy - 70.0f, 140.0f, 140.0f}, 70.0f, 44.0f,
               col(0xffd27a, 0.25f + 0.25f * pulse));
        if (pulse > 0.02f)
            L.ring(cx, dy, 26.0f + (1.0f - pulse) * 26.0f, 3.0f, col(0xfff3c4, pulse * 0.6f));
    }

    void draw_exit(DrawList &L) const
    {
        const float cx = vx(exit_x_);
        const float base = vy(floor_y_);
        const float pulse = 0.5f + 0.5f * std::sin(anim_time_ * 2.5f);
        const Color ink = col(0x1a1428);
        L.glow({cx - 200.0f, base - 320.0f, 400.0f, 360.0f}, 200.0f, 100.0f,
               col(0xffd27a, 0.20f + 0.10f * pulse));
        L.gradient_rect({cx - 44.0f, base - 260.0f, 88.0f, 230.0f}, 0.0f, col(0xfff0b0, 0.0f),
                        col(0xffd27a, 0.10f + 0.05f * pulse));
        const Rect outer{cx - 64.0f, base - 128.0f, 128.0f, 134.0f};
        L.rounded_rect({outer.x - 4.0f, outer.y - 4.0f, outer.w + 8.0f, outer.h + 8.0f}, 54.0f, ink);
        L.gradient_rect(outer, 52.0f, col(0x8c86ba), col(0x4b4678));
        if (theme_ == lemmings::Theme::Ice)
        {
            L.rounded_rect({outer.x - 4.0f, outer.y - 4.0f, outer.w + 8.0f, outer.h + 8.0f}, 54.0f, ink);
            L.gradient_rect(outer, 52.0f, col(0x9fd8f2), col(0x4a7fb0));
        }
        else if (theme_ == lemmings::Theme::Desert)
        {
            L.rounded_rect({outer.x - 4.0f, outer.y - 4.0f, outer.w + 8.0f, outer.h + 8.0f}, 54.0f, ink);
            L.gradient_rect(outer, 52.0f, col(0xe0ac6c), col(0x9a6234));
        }
        else if (theme_ == lemmings::Theme::Sea)
        {
            L.rounded_rect({outer.x - 4.0f, outer.y - 4.0f, outer.w + 8.0f, outer.h + 8.0f}, 54.0f, ink);
            L.gradient_rect(outer, 52.0f, col(0x6fd8d0), col(0x1e6f78));
        }
        else if (theme_ == lemmings::Theme::Mountain)
        {
            L.rounded_rect({outer.x - 4.0f, outer.y - 4.0f, outer.w + 8.0f, outer.h + 8.0f}, 54.0f, ink);
            L.gradient_rect(outer, 52.0f, col(0x9aa9b8), col(0x4d5c6b));
        }
        else if (theme_ == lemmings::Theme::Jungle)
        {
            L.rounded_rect({outer.x - 4.0f, outer.y - 4.0f, outer.w + 8.0f, outer.h + 8.0f}, 54.0f, ink);
            L.gradient_rect(outer, 52.0f, col(0x7aa87a), col(0x3b5e48));
        }
        L.bordered_rect(outer, 52.0f, Color{0, 0, 0, 0}, 4.0f, col(0xe3bd78));
        const Rect door{cx - 40.0f, base - 106.0f, 80.0f, 112.0f};
        L.rounded_rect({door.x - 3.0f, door.y - 3.0f, door.w + 6.0f, door.h + 6.0f}, 40.0f, ink);
        L.gradient_rect(door, 37.0f, col(0xfff8d8), col(0xffb659));
        L.gradient_rect({cx - 22.0f, base - 96.0f, 44.0f, 98.0f}, 22.0f, col(0xffffff, 0.35f),
                        col(0xffffff, 0.0f));
        L.rounded_rect({cx - 72.0f, base - 12.0f, 144.0f, 20.0f}, 6.0f, ink);
        L.gradient_rect({cx - 68.0f, base - 9.0f, 136.0f, 14.0f}, 4.0f, col(0x7f79ad), col(0x4d4878));
        L.line(cx - 62.0f, base - 8.0f, cx + 62.0f, base - 8.0f, 2.0f, col(0xe3bd78, 0.7f));
        const float hs = 1.0f + 0.06f * std::sin(anim_time_ * 3.0f);
        draw_heart(L, cx, base - 146.0f, 13.0f * hs, col(0xff6b81), 2.4f);
        for (int i = 0; i < 4; ++i)
        {
            const float a = anim_time_ * 0.9f + i * 1.57f;
            const float sx = cx + std::cos(a) * 58.0f;
            const float sy = base - 62.0f + std::sin(a * 1.3f) * 38.0f;
            L.circle(sx, sy, 2.6f, col(0xfff3c4, 0.4f + 0.4f * std::sin(a * 2.0f)));
        }
    }

    void draw_lemming(DrawList &L, const Lemming &l, bool hovered) const
    {
        const float sx = vx(l.x);
        const float sy = vy(l.y);
        const float f = static_cast<float>(l.dir);
        const Color ink = col(0x171226);
        const Color skin = col(0xffd8bb);
        const Color skin_light = col(0xffe8d2);
        const Color skin_shade = col(0xefa98b);
        const Color nose_col = col(0xffb49b);
        const Color tunic_a = col(0x4c72f2);
        const Color tunic_b = col(0x2b46bb);
        const Color tunic_dark = col(0x1d2e82);
        const Color sleeve = col(0x3a5ad6);
        const Color sleeve_back = col(0x2c47b4);
        const Color cuff = col(0xf6eddc);
        const Color hair_ink = col(0x123d2b);
        const Color leaf_dark = col(0x23793a);
        const Color boot = col(0xf2e2c8);
        const Color boot_shade = col(0xd6c19f);
        const Color eye_iris = col(0x5c62dd);
        const Color eye_iris_dark = col(0x393ca8);
        const Color eye_pupil = col(0x1c1737);
        const Color mouth_col = col(0x8a3a48);

        const bool walking = l.state == Lemming::walking;
        const bool falling = l.state == Lemming::falling;
        const bool digging = l.state == Lemming::digging;
        const bool bashing = l.state == Lemming::bashing;
        const bool mining = l.state == Lemming::mining;
        const bool building = l.state == Lemming::building;
        const bool blocking = l.state == Lemming::blocker;
        const bool climbing = l.state == Lemming::climbing;
        const bool working = digging || bashing || mining;

        float bob = 0.0f;
        if (walking)
            bob = -0.8f + std::sin(l.anim * 2.0f) * 1.0f;
        else if (working || building)
            bob = 1.8f + std::sin(l.anim * 1.8f) * 1.2f;
        else if (blocking)
            bob = 0.4f + std::sin(l.anim) * 0.7f;

        // Small shadow and compact selection ring for the smaller side-view lemming.
        if (!falling)
            L.rounded_rect({sx - 14.0f, sy - 3.0f, 28.0f, 6.5f}, 3.2f, col(0x120c1c, 0.30f));
        if (hovered)
        {
            const float pr = 1.0f + 0.08f * std::sin(anim_time_ * 8.0f);
            L.ring(sx, sy - 6.0f, 26.0f * pr, 3.0f, col(0xffe08a, 0.95f));
            L.glow({sx - 44.0f, sy - 54.0f, 88.0f, 88.0f}, 44.0f, 28.0f, col(0xffd27a, 0.32f));
            const float ay = sy - 84.0f - std::abs(std::sin(anim_time_ * 5.0f)) * 4.0f;
            L.triangle({sx - 8.0f, ay - 10.0f, 16.0f, 15.0f}, col(0xffe08a), 0.0f, kPi);
        }
        constexpr float kLemScale = 1.14f;
        L.push_transform(kLemScale, sx, sy, 0.0f, 0.0f);

        const float lean = (walking || building || climbing) ? static_cast<float>(l.dir) * 0.9f : 0.0f;
        const float bx = sx + lean;
        auto pt = [&](float x, float y) { return std::pair<float, float>{bx + x * f, sy + y}; };
        auto circle_o = [&](float x, float y, float r, Color fill, float ow = 2.0f) {
            const auto p = pt(x, y);
            L.circle(p.first, p.second, r + ow, ink);
            L.circle(p.first, p.second, r, fill);
        };
        auto leaf = [&](float x, float y, float len, float wid, float angle, Color c) {
            const auto p = pt(x, y);
            L.rotated_rect({p.first - wid * 0.5f, p.second - len * 0.5f, wid, len}, wid * 0.5f,
                           angle * f, c);
        };

        const float dig = l.anim;
        const float hair_wob = std::sin(l.anim * 2.0f + 0.7f) * 1.2f + (falling ? -2.4f : 0.0f);
        const float step = walking ? std::sin(l.anim) : 0.0f;

        // ---- limbs ----
        const float stride = walking ? step * 5.0f : (digging || bashing || mining ? 1.5f : 0.0f);
        float foot_bx = -2.4f - stride;
        float foot_fx = 2.4f + stride;
        float lift_b = walking ? std::max(0.0f, -step) * 2.0f : 0.0f;
        float lift_f = walking ? std::max(0.0f, step) * 2.0f : 0.0f;
        if (falling)
        {
            foot_bx = -6.0f;
            foot_fx = 5.5f;
            lift_b = 1.5f + std::sin(l.anim * 2.0f) * 1.0f;
            lift_f = -0.5f - std::sin(l.anim * 2.0f) * 1.0f;
        }
        else if (climbing)
        {
            const float cs = std::sin(l.anim);
            foot_bx = -2.5f;
            foot_fx = 3.0f;
            lift_b = 1.5f + std::max(0.0f, cs) * 3.0f;
            lift_f = 1.5f + std::max(0.0f, -cs) * 3.0f;
        }
        else if (working || blocking || building)
        {
            foot_bx = -3.0f;
            foot_fx = 3.0f;
        }

        auto draw_leg = [&](float foot_x, float lift, bool back) {
            const float hip_x = back ? -1.5f : 1.6f;
            const float hip_y = -9.5f + bob;
            const float fx = foot_x;
            const float fy = -3.2f - lift;
            const auto hip = pt(hip_x, hip_y);
            const auto foot = pt(fx, fy - 0.8f);
            L.line(hip.first, hip.second, foot.first, foot.second, 7.6f, ink);
            L.line(hip.first, hip.second, foot.first, foot.second, 4.2f,
                   back ? col(0x22358a) : col(0x2e4fb8));
            const auto sp = pt(fx + 1.6f, fy);
            L.rounded_rect({sp.first - 6.4f - 1.6f, sp.second - 2.9f - 1.6f, 12.8f + 3.2f, 5.8f + 3.2f},
                           3.8f, ink);
            L.rounded_rect({sp.first - 6.4f, sp.second - 2.9f, 12.8f, 5.8f}, 3.2f, boot);
            L.rounded_rect({sp.first - 4.5f, sp.second + 0.6f, 9.0f, 1.8f}, 0.9f, boot_shade);
        };
        auto draw_arm = [&](float hand_x, float hand_y, bool front) {
            const float shx = front ? 1.5f : -2.6f;
            const float shy = -23.5f + bob;
            const auto shoulder = pt(shx, shy);
            const auto hand = pt(hand_x, hand_y);
            const float mx = shx + (hand_x - shx) * 0.58f;
            const float my = shy + (hand_y - shy) * 0.58f;
            const auto mid = pt(mx, my);
            L.line(mid.first, mid.second, hand.first, hand.second, 7.2f, ink);
            L.line(mid.first, mid.second, hand.first, hand.second, 3.9f, skin);
            L.line(shoulder.first, shoulder.second, mid.first, mid.second, 8.6f, ink);
            L.line(shoulder.first, shoulder.second, mid.first, mid.second, 5.0f,
                   front ? sleeve : sleeve_back);
            circle_o(mx, my, 3.2f, cuff, 1.6f);
            circle_o(shx, shy, 4.6f, front ? sleeve : sleeve_back, 1.8f);
            circle_o(hand_x, hand_y, 4.2f, skin, 1.9f);
        };

        // Back arm (behind the torso).
        float back_hx = -5.0f;
        float back_hy = -15.0f + bob;
        if (walking)
        {
            back_hx = -5.5f + step * 4.2f;
            back_hy = -14.5f + bob;
        }
        else if (falling)
        {
            back_hx = -7.0f;
            back_hy = -33.0f - std::sin(l.anim * 2.0f) * 1.5f;
        }
        else if (working)
        {
            back_hx = 6.0f;
            back_hy = -12.5f - 1.8f * std::sin(dig * 2.0f);
        }
        else if (building)
        {
            back_hx = 4.2f;
            back_hy = -13.0f - 1.4f * std::sin(dig * 2.0f);
        }
        else if (blocking)
        {
            back_hx = -6.0f;
            back_hy = -16.0f + bob;
        }
        else if (climbing)
        {
            back_hx = -1.0f;
            back_hy = -36.0f - 4.5f * std::sin(dig * 1.6f);
        }
        draw_arm(back_hx, back_hy, false);

        // Back leg + torso + front leg.
        draw_leg(foot_bx, lift_b, true);
        {
            const float tx = bx - 7.6f;
            const float ty = sy - 28.6f + bob;
            L.rounded_rect({tx - 2.5f, ty - 2.5f, 16.0f + 5.0f, 22.4f + 5.0f}, 8.5f, ink);
            L.gradient_rect({tx, ty, 16.0f, 22.4f}, 7.0f, tunic_a, tunic_b);
            L.rounded_rect({tx + 1.6f, sy - 11.5f + bob, 12.8f, 5.0f}, 2.5f, tunic_dark.with_alpha(0.5f));
            // Pale collar at the neck.
            const auto c0 = pt(3.8f, -27.6f + bob);
            L.rounded_rect({c0.first - 4.2f, c0.second - 2.4f, 8.4f, 5.6f}, 2.6f, ink);
            L.rounded_rect({c0.first - 3.0f, c0.second - 1.2f, 6.0f, 3.6f}, 1.8f, cuff);
            L.rounded_rect({tx + 2.4f, ty + 4.5f, 4.0f, 8.0f}, 2.0f, col(0xffffff, 0.14f));
        }
        draw_leg(foot_fx, lift_f, false);

        // Front arm.
        float hand_x = 6.0f;
        float hand_y = -15.0f + bob;
        if (walking)
        {
            hand_x = 6.0f - step * 4.2f;
            hand_y = -14.5f + bob;
        }
        else if (falling)
        {
            hand_x = 9.5f;
            hand_y = -33.0f + std::sin(l.anim * 2.0f) * 1.5f;
        }
        else if (working)
        {
            hand_x = 9.2f;
            hand_y = -12.5f + 1.8f * std::sin(dig * 2.0f);
        }
        else if (building)
        {
            hand_x = 9.2f;
            hand_y = -13.0f + 1.4f * std::sin(dig * 2.0f);
        }
        else if (blocking)
        {
            hand_x = 16.0f;
            hand_y = -22.5f + bob + 0.7f * std::sin(dig * 2.0f);
        }
        else if (climbing)
        {
            hand_x = 7.5f;
            hand_y = -36.0f + 4.5f * std::sin(dig * 1.6f);
        }
        draw_arm(hand_x, hand_y, true);

        // ---- mallet / brick held in front ----
        if (working)
        {
            float hx2 = 11.0f;
            float hy2 = -3.0f;
            float swing = 0.45f * std::sin(dig * 2.0f);
            if (digging)
            {
                hx2 = 10.5f + 1.5f * std::sin(dig * 2.0f);
                hy2 = -2.0f + 2.6f * std::cos(dig * 2.0f);
                swing = 0.4f * std::sin(dig * 2.0f);
            }
            else if (bashing)
            {
                hx2 = 18.5f + 2.5f * std::sin(dig * 2.0f);
                hy2 = -10.5f + 1.5f * std::cos(dig * 2.0f);
                swing = 1.05f + 0.55f * std::sin(dig * 2.0f);
            }
            else
            {
                hx2 = 15.0f + 2.0f * std::sin(dig * 2.0f);
                hy2 = -3.0f + 2.2f * std::cos(dig * 2.0f);
                swing = 0.75f + 0.35f * std::sin(dig * 2.0f);
            }
            const auto h0 = pt(hand_x, hand_y);
            const auto h1 = pt(hx2, hy2);
            L.line(h0.first, h0.second, h1.first, h1.second, 6.6f, ink);
            L.line(h0.first, h0.second, h1.first, h1.second, 3.6f, col(0xc98d52));
            L.line(h0.first, h0.second, h1.first, h1.second, 1.3f, col(0xe9b877, 0.85f));
            const auto head = pt(hx2 + 1.4f, hy2 + 0.8f);
            L.rotated_rect({head.first - 11.5f, head.second - 7.6f, 23.0f, 15.2f}, 4.2f, swing * f, ink);
            L.rotated_rect({head.first - 9.4f, head.second - 5.8f, 18.8f, 11.6f}, 3.3f, swing * f,
                           col(0xb57945));
            L.rotated_rect({head.first - 6.0f, head.second - 3.2f, 12.0f, 6.0f}, 2.0f, swing * f,
                           col(0xe3b06c, 0.92f));
        }
        if (building)
        {
            const auto bp = pt(11.5f, -9.5f + 0.8f * std::sin(dig * 2.0f));
            const float ang = 0.12f * std::sin(dig * 2.0f);
            L.rotated_rect({bp.first - 9.5f, bp.second - 6.6f, 19.0f, 13.2f}, 2.4f, ang * f, ink);
            L.rotated_rect({bp.first - 7.6f, bp.second - 4.9f, 15.2f, 9.8f}, 1.8f, ang * f, col(0xc94f3d));
            L.rotated_rect({bp.first - 6.0f, bp.second - 3.6f, 12.0f, 3.4f}, 1.1f, ang * f,
                           col(0xff8b63, 0.65f));
            L.line(bp.first - 1.0f, bp.second - 4.4f, bp.first - 1.0f, bp.second + 4.4f, 1.2f,
                   col(0xe2b98d, 0.85f));
        }

        // ---- head in profile ----
        const float hy = -35.5f + bob;
        struct Clump
        {
            float x, y, r;
        };
        static constexpr Clump kBackClumps[] = {
            {-13.0f, -4.0f, 8.5f}, {-10.5f, -11.5f, 9.0f}, {-3.0f, -15.5f, 9.5f},
            {5.5f, -14.0f, 9.0f},  {10.0f, -6.5f, 8.0f},   {-15.0f, 1.5f, 6.5f},
            {1.0f, -18.5f, 7.0f},
        };
        for (const Clump &c : kBackClumps)
        {
            const auto p = pt(c.x, hy + c.y + hair_wob);
            L.circle(p.first, p.second, c.r + 2.2f, hair_ink);
        }
        for (const Clump &c : kBackClumps)
        {
            const auto p = pt(c.x, hy + c.y + hair_wob);
            L.circle(p.first, p.second, c.r - 0.7f, leaf_dark);
        }
        struct Frond
        {
            float x, y, len, wid, angle;
            std::uint32_t hex;
        };
        static constexpr Frond kBackFronds[] = {
            {-16.0f, -1.0f, 17.0f, 6.6f, 1.25f, 0x3fae3f}, {-14.0f, -10.0f, 18.0f, 6.6f, 0.90f, 0x6ed94a},
            {-8.0f, -16.0f, 18.0f, 6.6f, 0.55f, 0xa9f45e}, {0.0f, -19.0f, 17.0f, 6.4f, 0.18f, 0x6ed94a},
            {8.0f, -15.0f, 16.0f, 6.2f, -0.25f, 0x3fae3f}, {12.0f, -7.0f, 15.0f, 5.8f, -0.75f, 0x3fae3f},
            {-17.0f, 5.0f, 12.0f, 5.8f, 1.45f, 0x23793a}, {-8.0f, -9.0f, 15.0f, 5.8f, 0.75f, 0x6ed94a},
            {1.0f, -11.0f, 15.0f, 5.8f, 0.30f, 0xa9f45e},
        };
        for (const Frond &fr : kBackFronds)
            leaf(fr.x, hy + fr.y + hair_wob, fr.len, fr.wid, fr.angle, col(fr.hex));

        // Face: profile skin oval with the big nose pointing forward.
        {
            L.rounded_rect({bx - 9.6f, sy + hy - 12.0f - 2.2f, 22.0f + 4.4f, 24.0f + 4.4f}, 13.4f, ink);
            L.rounded_rect({bx - 9.6f, sy + hy - 12.0f, 22.0f, 24.0f}, 11.4f, skin);
            const auto hl = pt(2.5f, hy - 5.0f);
            L.circle(hl.first, hl.second, 6.4f, skin_light.with_alpha(0.4f));
            const auto cs = pt(-2.0f, hy + 8.0f);
            L.circle(cs.first, cs.second, 4.4f, skin_shade.with_alpha(0.32f));
            // Nose / muzzle.
            const auto n = pt(11.6f, hy + 4.0f);
            L.circle(n.first, n.second, 6.8f, ink);
            L.circle(n.first, n.second, 5.4f, skin_light);
            L.circle(n.first + 1.2f * f, n.second - 1.6f, 3.3f, nose_col);
            L.circle(n.first + 2.4f * f, n.second - 2.9f, 1.5f, col(0xffffff, 0.6f));
            L.circle(n.first - 1.8f * f, n.second + 2.8f, 1.9f, skin_shade.with_alpha(0.5f));
            // Single big oval eye on the visible side.
            const bool blink = walking && std::fmod(l.anim + l.phase, 3.4f) < 0.12f;
            const auto e = pt(6.2f, hy - 3.2f);
            if (blink)
            {
                L.line(e.first - 4.2f * f, e.second, e.first + 4.2f * f, e.second, 2.2f, ink);
            }
            else
            {
                const float ew = falling ? 9.2f : 8.6f;
                const float eh = falling ? 12.4f : 11.8f;
                L.rounded_rect({e.first - ew * 0.5f - 1.6f, e.second - eh * 0.5f - 1.6f, ew + 3.2f, eh + 3.2f},
                               5.4f, ink);
                L.rounded_rect({e.first - ew * 0.5f, e.second - eh * 0.5f, ew, eh}, 4.4f, col(0xffffff));
                const float ix = e.first + 1.2f * f;
                const float iy = e.second + 0.9f + (working ? 0.8f : 0.0f);
                L.circle(ix, iy, falling ? 3.3f : 3.0f, eye_iris);
                L.circle(ix, iy + 1.2f, falling ? 1.9f : 1.7f, eye_iris_dark);
                L.circle(ix + 0.2f * f, iy, falling ? 1.7f : 1.55f, eye_pupil);
                L.circle(ix - 1.0f * f, iy - 1.6f, 0.95f, col(0xffffff));
            }
            // Cheek blush and small mouth.
            const auto ck = pt(0.0f, hy + 4.5f);
            L.circle(ck.first, ck.second, 2.4f, col(0xff9d8a, 0.35f));
            const auto m = pt(3.6f, hy + 10.0f);
            if (working || falling || building || blocking)
            {
                L.circle(m.first, m.second, 2.1f, ink);
                L.circle(m.first, m.second, 1.25f, mouth_col);
            }
            else
            {
                L.line(m.first - 2.8f * f, m.second - 0.4f, m.first - 0.4f * f, m.second + 1.2f, 1.6f, ink);
                L.line(m.first - 0.4f * f, m.second + 1.2f, m.first + 2.4f * f, m.second + 0.2f, 1.6f, ink);
            }
        }

        // Front fringe and side tufts framing the eye.
        {
            struct FrontFrond
            {
                float x, y, len, wid, angle;
                std::uint32_t hex;
            };
            static constexpr FrontFrond kFringe[] = {
                {-10.0f, -2.0f, 13.0f, 5.6f, 1.35f, 0x3fae3f}, {-10.5f, 6.0f, 12.0f, 5.2f, 1.50f, 0x23793a},
                {2.5f, -13.0f, 11.0f, 5.2f, 0.25f, 0xa9f45e},  {8.5f, -11.4f, 10.0f, 4.8f, 0.55f, 0x8fe654},
                {-4.5f, -12.4f, 11.0f, 5.2f, 0.65f, 0x6ed94a}, {13.5f, -9.4f, 9.0f, 4.6f, 1.00f, 0x6ed94a},
                {-4.0f, -17.0f, 11.0f, 5.0f, 0.60f, 0xa9f45e}, {4.5f, -18.6f, 10.0f, 4.8f, 0.20f, 0xa9f45e},
            };
            for (const FrontFrond &fr : kFringe)
                leaf(fr.x, hy + fr.y + hair_wob, fr.len, fr.wid, fr.angle, col(fr.hex));
        }

        // Floater umbrella.
        if (l.floater && falling)
        {
            const auto top = pt(0.0f, -69.0f);
            L.line(top.first, top.second + 4.0f, top.first, top.second + 24.0f, 3.4f, ink);
            L.line(top.first, top.second + 4.0f, top.first, top.second + 24.0f, 1.8f, col(0xd9b076));
            L.rounded_rect({top.first - 25.0f, top.second - 6.0f, 50.0f, 16.0f}, 8.0f, ink);
            for (int i = 0; i < 3; ++i)
            {
                const Color uc = i == 0 ? col(0xffc857) : (i == 1 ? col(0xff7b6b) : col(0x6ee7ff));
                L.rounded_rect({top.first - 21.6f + i * 14.4f, top.second - 3.6f, 14.4f, 11.2f}, 5.6f, uc);
            }
            L.circle(top.first, top.second - 7.0f, 2.6f, col(0xfff3c4));
        }
        // Bomber fuse.
        if (l.bomb_timer > 0.0f)
        {
            const auto bp = pt(13.5f, hy - 4.0f);
            const float flash = std::fmod(anim_time_ * (l.bomb_timer < 1.5f ? 10.0f : 5.0f), 1.0f);
            const float r = 5.6f + 0.6f * std::sin(anim_time_ * 12.0f);
            L.circle(bp.first, bp.second, r + 1.8f, ink);
            L.circle(bp.first, bp.second, r, col(0x25233a));
            L.circle(bp.first - 1.7f * f, bp.second - 1.8f, 1.6f, col(0xffffff, 0.45f));
            L.line(bp.first + 1.4f * f, bp.second - r, bp.first + 5.0f * f, bp.second - r - 5.0f, 2.0f, ink);
            L.circle(bp.first + 5.5f * f, bp.second - r - 5.8f, 2.0f + 1.2f * flash, col(0xffb347));
            L.circle(bp.first + 5.5f * f, bp.second - r - 5.8f, 1.1f + 0.6f * flash, col(0xfff3c4));
        }
        L.pop_transform();
    }

    void draw_lemmings(DrawList &L) const
    {
        const bool hover_valid = hover_index_ >= 0 && tool_usable() && modal_ == Modal::none;
        for (std::size_t i = 0; i < lemmings_.size(); ++i)
        {
            const Lemming &l = lemmings_[i];
            if (l.removed)
                continue;
            const bool hov = hover_valid && static_cast<int>(i) == hover_index_;
            draw_lemming(L, l, hov);
        }
    }

    void draw_world_particles(DrawList &L) const
    {
        for (const Particle &p : particles_)
        {
            const float alpha = std::clamp(p.life / p.max_life, 0.0f, 1.0f);
            const float sx = vx(p.x);
            const float sy = vy(p.y);
            if (p.kind == PKind::dirt)
            {
                const float s = p.size * kScale;
                L.rotated_rect({sx - s * 0.5f, sy - s * 0.5f, s, s}, 1.2f, p.rot, p.color.with_alpha(alpha));
            }
            else if (p.kind == PKind::dust)
            {
                const float r = p.size * kScale * (1.0f + (1.0f - alpha) * 0.9f);
                L.circle(sx, sy, r, p.color.with_alpha(alpha * 0.7f));
            }
            else if (p.kind == PKind::sparkle)
            {
                const float r = p.size * kScale * (0.4f + alpha * 0.8f);
                L.circle(sx, sy, r, p.color.with_alpha(alpha));
                if (alpha > 0.5f)
                    L.glow({sx - 12.0f, sy - 12.0f, 24.0f, 24.0f}, 12.0f, 10.0f,
                           p.color.with_alpha(alpha * 0.35f));
            }
            else if (p.kind == PKind::heart)
            {
                draw_heart(L, sx, sy, p.size * kScale * 0.6f, p.color.with_alpha(alpha), 1.8f);
            }
        }
    }

    void draw_confetti(DrawList &L) const
    {
        for (const Particle &p : confetti_)
        {
            const float alpha = std::clamp(p.life / std::min(p.max_life, 1.5f), 0.0f, 1.0f);
            const float sx = vx(p.x);
            const float sy = vy(p.y);
            const float w = p.size * kScale;
            L.rotated_rect({sx - w * 0.5f, sy - w, w, w * 1.7f}, w * 0.25f, p.rot,
                           p.color.with_alpha(alpha));
        }
    }

    void draw_cursor(DrawList &L) const
    {
        const float cx = vx(cursor_x_);
        const float cy = vy(cursor_y_);
        const Color gold = col(0xffe08a);
        const Color base = cursor_flash_ > 0.01f ? col(0xff6b6b) : gold;
        const float pulse = 1.0f + 0.07f * std::sin(anim_time_ * 6.0f);
        L.glow({cx - 34.0f, cy - 34.0f, 68.0f, 68.0f}, 34.0f, 22.0f,
               (hovered_any_ ? col(0x9bffb0, 0.35f) : col(0xffe08a, 0.22f)));
        L.ring(cx, cy, 17.0f * pulse, 2.8f, col(0x1a1428, 0.55f));
        L.ring(cx, cy, 17.0f * pulse, 1.7f, base);
        L.circle(cx, cy, 3.4f, base);
        for (int i = 0; i < 4; ++i)
        {
            const float a = i * kPi * 0.5f;
            const float ux = std::cos(a);
            const float uy = std::sin(a);
            L.line(cx + ux * 22.0f, cy + uy * 22.0f, cx + ux * 30.0f, cy + uy * 30.0f, 3.0f,
                   col(0x1a1428, 0.55f));
            L.line(cx + ux * 22.0f, cy + uy * 22.0f, cx + ux * 30.0f, cy + uy * 30.0f, 1.8f, base);
        }
        if (hovered_any_ && hover_index_ >= 0 &&
            static_cast<std::size_t>(hover_index_) < lemmings_.size())
        {
            const char *label = skill_name(selected_skill_);
            const float text_w = fonts_.semibold.measure(label, 18.0f);
            const float chip_w = 56.0f + text_w + 18.0f;
            const float chip_x = std::clamp(cx - chip_w * 0.5f, 24.0f, 1920.0f - chip_w - 24.0f);
            const float chip_y = std::max(kWorldTop + 14.0f, cy - 72.0f);
            L.rounded_rect({chip_x, chip_y, chip_w, 38.0f}, 19.0f, col(0x121a2e, 0.92f));
            L.bordered_rect({chip_x, chip_y, chip_w, 38.0f}, 19.0f, Color{0, 0, 0, 0}, 2.0f,
                            col(0xffd27a, 0.75f));
            ui::draw_button(L, fonts_, ui::GlyphStyle::dark(), ui::Button::cross, chip_x + 14.0f,
                            chip_y + 19.0f, 26.0f);
            ui::text(L, fonts_.semibold, label, chip_x + 46.0f, chip_y + 26.0f, 18.0f,
                     col(0xfff3c4));
        }
    }

    void draw_skill_icon(DrawList &L, int idx, float cx, float cy, float r, Color c) const
    {
        const Color ink = col(0x1a1428);
        switch (idx)
        {
        case 0: // climber: ladder
            for (float dx : {-0.48f, 0.48f})
                L.line(cx + dx * r, cy - 0.85f * r, cx + dx * r, cy + 0.85f * r, 0.17f * r, c);
            for (float dy : {-0.52f, 0.0f, 0.52f})
                L.line(cx - 0.48f * r, cy + dy * r, cx + 0.48f * r, cy + dy * r, 0.15f * r, c);
            break;
        case 1: // floater: umbrella
        {
            float xy[20];
            const float R = 0.88f * r;
            for (int k = 0; k < 9; ++k)
            {
                const float a = kPi * static_cast<float>(k) / 8.0f;
                xy[k * 2] = cx + std::cos(a) * R;
                xy[k * 2 + 1] = cy - 0.12f * r - std::sin(a) * R * 0.82f;
            }
            L.polygon(xy, 9, c);
            L.line(cx, cy - 0.14f * r, cx, cy + 0.72f * r, 0.17f * r, c);
            L.line(cx, cy + 0.72f * r, cx + 0.3f * r, cy + 0.72f * r, 0.17f * r, c);
            L.line(cx + 0.3f * r, cy + 0.72f * r, cx + 0.3f * r, cy + 0.52f * r, 0.17f * r, c);
            break;
        }
        case 2: // bomber: bomb
            L.circle(cx - 0.06f * r, cy + 0.18f * r, 0.56f * r, c);
            L.line(cx + 0.26f * r, cy - 0.28f * r, cx + 0.58f * r, cy - 0.66f * r, 0.17f * r, c);
            L.circle(cx + 0.68f * r, cy - 0.76f * r, 0.22f * r, c);
            L.circle(cx - 0.26f * r, cy + 0.02f * r, 0.14f * r, ink);
            break;
        case 3: // blocker: stop octagon
        {
            float xy[16];
            for (int k = 0; k < 8; ++k)
            {
                const float a = kPi / 8.0f + static_cast<float>(k) * kPi / 4.0f;
                xy[k * 2] = cx + std::cos(a) * 0.84f * r;
                xy[k * 2 + 1] = cy + std::sin(a) * 0.84f * r;
            }
            L.polygon(xy, 8, c);
            L.rounded_rect({cx - 0.46f * r, cy - 0.13f * r, 0.92f * r, 0.26f * r}, 0.13f * r, ink);
            break;
        }
        case 4: // builder: brick wall
            L.rounded_rect({cx - 0.82f * r, cy + 0.12f * r, 0.76f * r, 0.46f * r}, 0.12f * r, c);
            L.rounded_rect({cx + 0.06f * r, cy + 0.12f * r, 0.76f * r, 0.46f * r}, 0.12f * r, c);
            L.rounded_rect({cx - 0.42f * r, cy - 0.42f * r, 0.84f * r, 0.46f * r}, 0.12f * r, c);
            L.rounded_rect({cx - 0.82f * r, cy - 0.82f * r, 0.34f * r, 0.32f * r}, 0.1f * r, c);
            break;
        case 5: // basher: mallet
            L.line(cx - 0.52f * r, cy + 0.78f * r, cx + 0.4f * r, cy - 0.5f * r, 0.22f * r, c);
            L.rotated_rect({cx - 0.05f * r, cy - 0.86f * r, 1.5f * r, 0.66f * r}, 0.22f * r, 0.62f, c);
            break;
        case 6: // miner: pickaxe
            L.line(cx - 0.66f * r, cy + 0.86f * r, cx + 0.34f * r, cy - 0.56f * r, 0.2f * r, c);
            L.line(cx - 0.78f * r, cy - 0.16f * r, cx + 0.34f * r, cy - 0.8f * r, 0.24f * r, c);
            L.line(cx + 0.34f * r, cy - 0.8f * r, cx + 0.92f * r, cy - 0.28f * r, 0.22f * r, c);
            break;
        default: // digger: shovel
            L.line(cx + 0.58f * r, cy - 0.82f * r, cx - 0.24f * r, cy + 0.16f * r, 0.2f * r, c);
            L.circle(cx + 0.62f * r, cy - 0.86f * r, 0.18f * r, c);
            L.rotated_rect({cx - 0.76f * r, cy - 0.04f * r, 0.82f * r, 1.06f * r}, 0.3f * r, 0.62f, c);
            break;
        }
    }

    void draw_hud(DrawList &L) const
    {
        const lemmings::LevelDef &def = def_;
        const Color white = col(0xffffff);
        const Color gold = accent_;
        const Color ink = col(0x1a1428);

        // ---- top bar ----
        L.gradient_rect({0.0f, 0.0f, 1920.0f, 90.0f}, 0.0f, col(0x0c1428, 0.97f), col(0x080d1b, 0.97f));
        L.gradient_rect_h({0.0f, 87.0f, 1920.0f, 3.0f}, 0.0f, gold.with_alpha(0.8f), col(0x5eead4, 0.55f));
        L.glow({0.0f, 0.0f, 620.0f, 90.0f}, 0.0f, 40.0f, gold.with_alpha(0.08f));

        char number[8];
        std::snprintf(number, sizeof(number), "%02d", level_ + 1);
        L.rounded_rect({36.0f, 22.0f, 92.0f, 46.0f}, 13.0f, ink);
        L.gradient_rect({39.0f, 25.0f, 86.0f, 40.0f}, 10.0f, col(0xffe08a), col(0xffb347));
        ui::text(L, fonts_.pixel, "FUN", 82.0f, 52.0f, 17.0f, col(0x3a2a1a), gfx::Align::center);
        ui::text(L, fonts_.pixel, number, 146.0f, 56.0f, 30.0f, gold);
        const char *title_txt = level_title_text(def);
        const char *sub_txt = level_subtitle_text(def);
        const float title_size = std::string(title_txt).size() > 14 ? 18.0f : 22.0f;
        ui::text(L, fonts_.pixel, title_txt, 224.0f, 51.0f, title_size, white);
        ui::text(L, fonts_.regular, sub_txt, 226.0f, 75.0f, 16.0f, white.with_alpha(0.62f));

        char out_buf[32];
        char in_buf[32];
        char pct_buf[32];
        char time_buf[32];
        std::snprintf(out_buf, sizeof(out_buf), "%d/%d", spawned_, def.total);
        std::snprintf(in_buf, sizeof(in_buf), "%d", saved_);
        std::snprintf(pct_buf, sizeof(pct_buf), "%d%%", saved_ * 100 / std::max(def.total, 1));
        const int total_sec = static_cast<int>(std::ceil(time_left_));
        std::snprintf(time_buf, sizeof(time_buf), "%d:%02d", total_sec / 60, total_sec % 60);
        char goal_buf[32];
        std::snprintf(goal_buf, sizeof(goal_buf), tr("OBJECTIF %d %%", "GOAL %d %%"), def.required * 100 / std::max(def.total, 1));

        struct StatCard
        {
            const char *label;
            const char *value;
            std::uint32_t accent;
            int icon;
        };
        const StatCard cards[4] = {
            {tr("SORTIS", "OUT"), out_buf, 0x7ee24a, 0},
            {tr("SAUVES", "SAVED"), in_buf, 0xff8fab, 1},
            {goal_buf, pct_buf, static_cast<std::uint32_t>(saved_ >= def.required ? 0xffd166 : 0xb69cff), 2},
            {tr("TEMPS", "TIME"), time_buf, static_cast<std::uint32_t>(time_left_ < 30.0f ? 0xff6b6b : 0x6fd8ff), 3},
        };
        const float card_w = 176.0f;
        const float card_h = 66.0f;
        const float gap = 12.0f;
        const float start_x = 1920.0f - 36.0f - (card_w * 4.0f + gap * 3.0f);
        for (int i = 0; i < 4; ++i)
        {
            const StatCard &c = cards[i];
            const float x = start_x + static_cast<float>(i) * (card_w + gap);
            const float y = 12.0f;
            const Color accent = col(c.accent);
            if (i == 3 && time_left_ < 30.0f)
            {
                const float p = 0.5f + 0.5f * std::sin(anim_time_ * 7.0f);
                L.glow({x - 10.0f, y - 8.0f, card_w + 20.0f, card_h + 16.0f}, 18.0f, 24.0f,
                       accent.with_alpha(0.18f + 0.22f * p));
            }
            L.rounded_rect({x, y, card_w, card_h}, 16.0f, col(0x111a30, 0.92f));
            L.bordered_rect({x, y, card_w, card_h}, 16.0f, Color{0, 0, 0, 0}, 1.6f,
                            accent.with_alpha(0.45f));
            const float ix = x + 36.0f;
            const float iy = y + card_h * 0.5f;
            L.circle(ix, iy, 24.0f, accent.with_alpha(0.16f));
            L.ring(ix, iy, 24.0f, 2.0f, accent.with_alpha(0.55f));
            if (c.icon == 0)
            {
                L.circle(ix, iy + 2.0f, 10.5f, col(0xffdfb8));
                L.circle(ix - 6.0f, iy - 9.0f, 5.0f, col(0x8fe24f));
                L.circle(ix, iy - 11.0f, 5.5f, col(0xbdf862));
                L.circle(ix + 6.0f, iy - 9.0f, 5.0f, col(0x8fe24f));
                L.circle(ix - 3.5f, iy + 1.0f, 2.6f, white);
                L.circle(ix + 3.5f, iy + 1.0f, 2.6f, white);
                L.circle(ix - 3.5f, iy + 1.2f, 1.3f, col(0x231c36));
                L.circle(ix + 3.5f, iy + 1.2f, 1.3f, col(0x231c36));
            }
            else if (c.icon == 1)
                draw_heart(L, ix, iy, 11.0f, accent, 2.0f);
            else if (c.icon == 2)
            {
                L.ring(ix, iy, 13.0f, 3.2f, accent);
                L.ring(ix, iy, 7.0f, 2.4f, accent.with_alpha(0.65f));
                L.circle(ix, iy, 3.0f, accent);
            }
            else
            {
                L.circle(ix, iy, 13.5f, ink);
                L.circle(ix, iy, 11.5f, accent);
                L.line(ix, iy, ix, iy - 6.5f, 2.4f, ink);
                L.line(ix, iy, ix + 5.0f, iy + 2.6f, 2.4f, ink);
                L.circle(ix, iy, 1.8f, ink);
            }
            ui::text(L, fonts_.semibold, c.label, x + 68.0f, y + 27.0f, 11.5f, accent.with_alpha(0.95f),
                     gfx::Align::left, 1.0f);
            ui::text(L, fonts_.mono, c.value, x + 68.0f, y + 57.0f, 25.0f, white);
        }

        // ---- bottom bar ----
        L.gradient_rect({0.0f, 990.0f, 1920.0f, 90.0f}, 0.0f, col(0x080d1b, 0.97f), col(0x0d1529, 0.97f));
        L.gradient_rect_h({0.0f, 990.0f, 1920.0f, 3.0f}, 0.0f, col(0x5eead4, 0.5f), gold.with_alpha(0.75f));

        // Selected skill summary on the left.
        {
            const int sel = selected_skill_;
            const bool ok = skills_[sel] > 0;
            const Color sc = ok ? gold : col(0x7c849c);
            const float ex = 60.0f;
            const float ey = 1045.0f;
            L.circle(ex, ey, 29.0f, ink);
            L.circle(ex, ey, 25.0f, ok ? col(0x243356) : col(0x1a2136));
            L.ring(ex, ey, 25.0f, 2.4f, sc.with_alpha(0.85f));
            draw_skill_icon(L, sel, ex, ey, 17.0f, sc);
            ui::text(L, fonts_.semibold, skill_name(sel), 102.0f, 1038.0f, 19.0f,
                     ok ? white : white.with_alpha(0.45f), gfx::Align::left, 0.8f);
            ui::text(L, fonts_.regular, tr("Competence · L1 / R1", "Skill · L1 / R1"), 102.0f, 1060.0f, 12.5f,
                     white.with_alpha(0.55f));
            char count_buf[24];
            std::snprintf(count_buf, sizeof(count_buf), "×%d", skills_[sel]);
            ui::text(L, fonts_.mono, count_buf, 300.0f, 1052.0f, 25.0f, sc, gfx::Align::right);
        }

        // Eight skill slots, Amiga style.
        const float slot_w = 100.0f;
        const float slot_h = 72.0f;
        const float slot_gap = 7.0f;
        const float slots_x = 322.0f;
        const float slots_y = 1000.0f;
        for (int i = 0; i < kSkillCount; ++i)
        {
            const float x = slots_x + static_cast<float>(i) * (slot_w + slot_gap);
            const bool sel = i == selected_skill_;
            const bool has = skills_[i] > 0;
            if (sel)
            {
                L.glow({x - 8.0f, slots_y - 6.0f, slot_w + 16.0f, slot_h + 12.0f}, 16.0f, 26.0f,
                       gold.with_alpha(0.25f));
                L.gradient_rect({x, slots_y, slot_w, slot_h}, 14.0f, mix(gold, col(0xfff3c4), 0.25f), gold);
                L.bordered_rect({x, slots_y, slot_w, slot_h}, 14.0f, Color{0, 0, 0, 0}, 2.4f, ink.with_alpha(0.7f));
                draw_skill_icon(L, i, x + slot_w * 0.5f, slots_y + 28.0f, 17.0f, ink);
                char cb[16];
                std::snprintf(cb, sizeof(cb), "%d", skills_[i]);
                ui::text(L, fonts_.mono, cb, x + slot_w * 0.5f, slots_y + 65.0f, 17.0f, ink,
                         gfx::Align::center);
            }
            else
            {
                L.rounded_rect({x, slots_y, slot_w, slot_h}, 14.0f, col(0x111a30, 0.92f));
                L.bordered_rect({x, slots_y, slot_w, slot_h}, 14.0f, Color{0, 0, 0, 0}, 1.6f,
                                (has ? accent_ : col(0x6a738e)).with_alpha(has ? 0.35f : 0.22f));
                const Color ic = has ? accent_ : col(0x5b647c);
                draw_skill_icon(L, i, x + slot_w * 0.5f, slots_y + 28.0f, 17.0f, ic);
                char cb[16];
                std::snprintf(cb, sizeof(cb), "%d", skills_[i]);
                ui::text(L, fonts_.mono, cb, x + slot_w * 0.5f, slots_y + 65.0f, 17.0f,
                         has ? white.with_alpha(0.85f) : col(0x5b647c), gfx::Align::center);
            }
        }

        // Controller hints between the skill slots and the speed pill.
        const ui::Hint kHints[] = {
            {ui::Button::left_stick, tr("Viser", "Aim")},
            {ui::Button::cross, tr("Assigner", "Assign")},
            {ui::Button::circle, "Pause"},
            {ui::Button::options, editor_test_ ? tr("Editeur", "Editor") : tr("Menu", "Menu")},
        };
        ui::HintLayout hl;
        hl.size = 30.0f;
        hl.text_size = 17.0f;
        hl.cy = 1037.0f;
        hl.item_gap = 18.0f;
        hl.font = &fonts_.semibold;
        const float hints_w = ui::measure_hints(fonts_, kHints, 4, hl);
        const float hints_x = 1215.0f + (1710.0f - 1215.0f - hints_w) * 0.5f;
        ui::draw_hints(L, fonts_, ui::GlyphStyle::dark(), kHints, 4, hints_x, false, hl);

        // Speed pill.
        const bool fast = speed_ > 1.5f && modal_ == Modal::none && !paused_;
        const float sp_x = 1728.0f;
        const float sp_y = 1016.0f;
        L.rounded_rect({sp_x, sp_y, 156.0f, 44.0f}, 22.0f,
                       fast ? col(0xffb347, 0.95f) : col(0x141f38, 0.95f));
        if (!fast)
            L.bordered_rect({sp_x, sp_y, 156.0f, 44.0f}, 22.0f, Color{0, 0, 0, 0}, 1.8f,
                            col(0xffffff, 0.16f));
        ui::text(L, fonts_.semibold, fast ? "R2  ×3" : "R2  ×1", sp_x + 78.0f, sp_y + 29.0f, 17.0f,
                 fast ? col(0x2c1c0c) : white.with_alpha(0.72f), gfx::Align::center, 0.8f);

        if (cursor_flash_ > 0.02f && modal_ == Modal::none)
        {
            const float a = std::min(1.0f, cursor_flash_ * 1.6f);
            const float w = 350.0f;
            L.rounded_rect({960.0f - w * 0.5f, 102.0f, w, 38.0f}, 19.0f, col(0x2a1220, 0.9f * a));
            ui::text(L, fonts_.semibold, tr("Visez un lemming avec le reticule", "Aim at a lemming with the cursor"), 960.0f, 128.0f, 18.0f,
                     col(0xffb3b3, a), gfx::Align::center);
        }
    }

    void draw_quick_pause(DrawList &L) const
    {
        L.rounded_rect({0.0f, 0.0f, 1920.0f, 1080.0f}, 0.0f, col(0x060a18, 0.45f));
        L.rounded_rect({690.0f, 440.0f, 540.0f, 200.0f}, 30.0f, col(0x111a30, 0.96f));
        L.bordered_rect({690.0f, 440.0f, 540.0f, 200.0f}, 30.0f, Color{0, 0, 0, 0}, 2.4f,
                        col(0xffd166, 0.7f));
        ui::text(L, fonts_.pixel, "PAUSE", 960.0f, 520.0f, 34.0f, col(0xffd166), gfx::Align::center);
        ui::text(L, fonts_.regular, tr("Appuyez sur Rond pour reprendre", "Press Circle to resume"), 960.0f, 572.0f, 22.0f,
                 col(0xffffff, 0.8f), gfx::Align::center);
        ui::text(L, fonts_.regular, tr("Options : menu  ·  Toucher : recommencer", "Options: menu  ·  Touchpad: restart"), 960.0f, 604.0f, 16.0f,
                 col(0xffffff, 0.5f), gfx::Align::center);
    }

    void draw_pause_menu(DrawList &L) const
    {
        const float t = std::min(1.0f, modal_t_ / 0.2f);
        const float ease = tween::smoothstep(t);
        L.rounded_rect({0.0f, 0.0f, 1920.0f, 1080.0f}, 0.0f, col(0x060a18, 0.62f * ease));
        L.push_opacity(ease);
        const float yoff = (1.0f - ease) * 26.0f;
        const Rect panel{590.0f, 110.0f + yoff, 740.0f, 850.0f};
        L.shadow({panel.x + 10.0f, panel.y + 26.0f, panel.w - 20.0f, panel.h}, 32.0f, 60.0f,
                 col(0x000000, 0.55f));
        L.gradient_rect(panel, 32.0f, col(0x17223c), col(0x0b1224));
        L.bordered_rect(panel, 32.0f, Color{0, 0, 0, 0}, 2.4f, accent_.with_alpha(0.55f));
        ui::text(L, fonts_.pixel, "PAUSE", 960.0f, panel.y + 70.0f, 30.0f, accent_,
                 gfx::Align::center);
        ui::text(L, fonts_.regular, level_title_text(def_), 960.0f, panel.y + 106.0f, 20.0f,
                 col(0xffffff, 0.65f), gfx::Align::center, 1.5f);
        char level_item[64];
        std::snprintf(level_item, sizeof(level_item), tr("Changer de niveau (%d/%d)", "Change level (%d/%d)"),
                      ((level_ + 1) % level_count()) + 1, level_count());
        const char *items[6] = {tr("Reprendre", "Resume"), tr("Recommencer", "Restart"), level_item,
                                tr("Editeur de niveaux", "Level editor"),
                                tr("Passer en anglais", "Switch to French"), tr("Quitter", "Quit")};
        for (int i = 0; i < 6; ++i)
        {
            const Rect r{panel.x + 90.0f, panel.y + 134.0f + i * 82.0f, panel.w - 180.0f, 64.0f};
            const bool sel = menu_index_ == i;
            if (sel)
            {
                L.glow({r.x - 12.0f, r.y - 10.0f, r.w + 24.0f, r.h + 20.0f}, 20.0f, 30.0f,
                       accent_.with_alpha(0.24f));
                L.gradient_rect(r, 20.0f, mix(accent_, col(0xffffff), 0.2f), accent_);
            }
            else
            {
                L.rounded_rect(r, 20.0f, col(0x1a2744, 0.85f));
                L.bordered_rect(r, 20.0f, Color{0, 0, 0, 0}, 1.8f, col(0xffffff, 0.12f));
            }
            ui::text(L, fonts_.semibold, items[i], 960.0f, r.y + 42.0f, 24.0f,
                     sel ? col(0x201810) : col(0xffffff, 0.9f), gfx::Align::center);
        }
        const ui::Hint kHints[] = {
            {ui::Button::dpad, tr("Choisir", "Select")},
            {ui::Button::cross, tr("Valider", "Confirm")},
            {ui::Button::circle, tr("Retour", "Back")},
        };
        ui::HintLayout hl;
        hl.size = 32.0f;
        hl.text_size = 19.0f;
        hl.cy = panel.y + panel.h - 38.0f;
        hl.item_gap = 32.0f;
        hl.font = &fonts_.semibold;
        const float w = ui::measure_hints(fonts_, kHints, 3, hl);
        ui::draw_hints(L, fonts_, ui::GlyphStyle::dark(), kHints, 3, 960.0f - w * 0.5f, false, hl);
        L.pop_opacity();
    }

    void draw_end_modal(DrawList &L) const
    {
        const bool won = modal_ == Modal::won;
        const float t = std::min(1.0f, modal_t_ / 0.35f);
        const float ease = tween::back_out(t);
        const float fade = tween::smoothstep(t);
        const lemmings::LevelDef &def = def_;
        const Color accent = won ? col(0xffd166) : col(0xff7b7b);
        L.rounded_rect({0.0f, 0.0f, 1920.0f, 1080.0f}, 0.0f, col(0x060a18, 0.62f * fade));
        L.push_opacity(fade);
        const float yoff = (1.0f - ease) * 60.0f;
        const Rect panel{570.0f, 250.0f + yoff, 780.0f, 560.0f};
        L.shadow({panel.x + 10.0f, panel.y + 28.0f, panel.w - 20.0f, panel.h}, 34.0f, 64.0f,
                 col(0x000000, 0.6f));
        L.gradient_rect(panel, 34.0f, col(0x17223c), col(0x0a1020));
        L.bordered_rect(panel, 34.0f, Color{0, 0, 0, 0}, 2.6f, accent.with_alpha(0.7f));
        L.glow({panel.x + 110.0f, panel.y - 30.0f, panel.w - 220.0f, 120.0f}, 40.0f, 60.0f,
               accent.with_alpha(0.18f));
        ui::text(L, fonts_.pixel, won ? tr("NIVEAU TERMINE !", "LEVEL COMPLETE!") : tr("OH NON !", "OH NO!"),
                 960.0f, panel.y + 86.0f, 31.0f, accent, gfx::Align::center);
        ui::text(L, fonts_.regular,
                 won ? tr("Les lemmings ont retrouve leur chemin vers la sortie.",
                          "The lemmings found their way to the exit.")
                     : (lemmings_.empty() && saved_ < def.required
                            ? tr("Pas assez de lemmings ont atteint la sortie...",
                                 "Not enough lemmings reached the exit...")
                            : tr("Le temps est ecoule avant la sortie !",
                                 "Time ran out before the exit!")),
                 960.0f, panel.y + 130.0f, 20.0f, col(0xffffff, 0.72f), gfx::Align::center);

        // Stars / medal.
        const int stars = won ? (saved_ >= def.total ? 3 : ((saved_ * 2 >= def.total) ? 2 : 1)) : 0;
        for (int i = 0; i < 3; ++i)
        {
            const float sx = 960.0f + (i - 1) * 86.0f;
            const float sy = panel.y + 196.0f - (i == 1 ? 10.0f : 0.0f);
            const bool lit = i < stars;
            L.star(sx, sy, i == 1 ? 34.0f : 29.0f, lit ? accent : col(0x243356),
                   lit ? 0.0f : 2.0f);
            if (lit)
                L.glow({sx - 40.0f, sy - 40.0f, 80.0f, 80.0f}, 40.0f, 26.0f, accent.with_alpha(0.26f));
        }

        // Stats row.
        const float sy = panel.y + 262.0f;
        const Rect s1{panel.x + 70.0f, sy, 300.0f, 116.0f};
        const Rect s2{panel.x + 410.0f, sy, 300.0f, 116.0f};
        for (const Rect &r : {s1, s2})
        {
            L.rounded_rect(r, 22.0f, col(0x101a30, 0.92f));
            L.bordered_rect(r, 22.0f, Color{0, 0, 0, 0}, 1.8f, col(0xffffff, 0.12f));
        }
        char b1[48];
        char b2[48];
        std::snprintf(b1, sizeof(b1), "%d / %d", saved_, def.total);
        const int left_sec = static_cast<int>(std::ceil(time_left_));
        std::snprintf(b2, sizeof(b2), "%d:%02d", left_sec / 60, left_sec % 60);
        ui::text(L, fonts_.semibold, tr("LEMMINGS SAUVES", "LEMMINGS SAVED"), s1.x + s1.w * 0.5f, s1.y + 38.0f, 15.0f,
                 Color{accent.r, accent.g, accent.b, 0.9f}, gfx::Align::center, 1.3f);
        ui::text(L, fonts_.mono, b1, s1.x + s1.w * 0.5f, s1.y + 84.0f, 38.0f, col(0xffffff),
                 gfx::Align::center);
        ui::text(L, fonts_.semibold, tr("TEMPS RESTANT", "TIME LEFT"), s2.x + s2.w * 0.5f, s2.y + 38.0f, 15.0f,
                 col(0x6fd8ff, 0.9f), gfx::Align::center, 1.3f);
        ui::text(L, fonts_.mono, b2, s2.x + s2.w * 0.5f, s2.y + 84.0f, 38.0f, col(0xffffff),
                 gfx::Align::center);

        const bool has_next = won && level_ + 1 < level_count();
        const ui::Hint kHints[2] = {
            {ui::Button::cross,
             editor_test_ ? tr("Retour editeur", "Back to editor")
                          : (has_next ? tr("Niveau suivant", "Next level")
                                      : (won ? tr("Rejouer", "Replay") : tr("Reessayer", "Try again")))},
            {ui::Button::options, editor_test_ ? tr("Retour editeur", "Back to editor") : tr("Quitter", "Quit")},
        };
        ui::HintLayout hl;
        hl.size = 36.0f;
        hl.text_size = 21.0f;
        hl.cy = panel.y + panel.h - 54.0f;
        hl.item_gap = 40.0f;
        hl.font = &fonts_.semibold;
        const float w = ui::measure_hints(fonts_, kHints, 2, hl);
        ui::draw_hints(L, fonts_, ui::GlyphStyle::dark(), kHints, 2, 960.0f - w * 0.5f, false, hl);
        L.pop_opacity();
    }

    // ---------------------------------------------------------------- editor
    static constexpr float kEditorBrushSizes[4] = {2.5f, 4.5f, 8.0f, 12.0f};
    const char *editor_tool_name(int i) const
    {
        static constexpr const char *kFr[5] = {"PEINDRE", "GOMME", "PLACER IN", "PLACER OUT",
                                               "OBJECTIF"};
        static constexpr const char *kEn[5] = {"PAINT", "ERASE", "PLACE IN", "PLACE OUT",
                                               "GOAL"};
        return english_ ? kEn[std::clamp(i, 0, 4)] : kFr[std::clamp(i, 0, 4)];
    }
    const char *editor_material_name(int i) const
    {
        static constexpr const char *kFr[6] = {"TERRE", "HERBE", "GLACE", "NEIGE",
                                               "BRIQUE", "ROCHE"};
        static constexpr const char *kEn[6] = {"EARTH", "GRASS", "ICE", "SNOW",
                                               "BRICK", "ROCK"};
        return english_ ? kEn[std::clamp(i, 0, 5)] : kFr[std::clamp(i, 0, 5)];
    }
    static constexpr std::uint8_t kEditorMaterials[6] = {lemmings::Soil, lemmings::Grass,
                                                         lemmings::Ice,  lemmings::Snow,
                                                         lemmings::Brick, lemmings::Rock};

    void init_editor_new(lemmings::Theme theme)
    {
        custom_ = CustomLevel{};
        custom_.theme = theme;
        custom_.required = 1;
        custom_.spawn_x = 180.0f;
        custom_.spawn_y = 208.0f;
        custom_.exit_x = 520.0f;
        custom_.floor_y = 260.0f;
        theme_ = theme;
        accent_ = col(theme_accent(theme_));
        lemmings::build_editor_template(world_, theme_);
        custom_.cells = world_.cells;
        world_.rgba.assign(static_cast<std::size_t>(lemmings::kTexW) * lemmings::kTexH * 4, 0);
        lemmings::paint_terrain_rect(world_, 0, 0, lemmings::kWorldW, lemmings::kWorldH, theme_);
        dirty_ = false;
        upload_terrain_full();
        update_background_texture();
    }

    void enter_editor()
    {
        editor_ = true;
        editor_test_ = false;
        editor_menu_ = false;
        editor_tool_ = 0;
        editor_material_ = 1;
        editor_brush_index_ = 2;
        editor_msg_.clear();
        editor_msg_timer_ = 0.0f;
        prev_l2_ = prev_r2_ = false;
        lemmings_.clear();
        particles_.clear();
        confetti_.clear();
        paused_ = false;
        modal_ = Modal::none;
        hover_index_ = -1;
        hovered_any_ = false;
        if (custom_.valid &&
            custom_.cells.size() == static_cast<std::size_t>(lemmings::kWorldW) * lemmings::kWorldH)
        {
            theme_ = custom_.theme;
            accent_ = col(theme_accent(theme_));
            world_.cells = custom_.cells;
            world_.rgba.assign(static_cast<std::size_t>(lemmings::kTexW) * lemmings::kTexH * 4, 0);
            lemmings::paint_terrain_rect(world_, 0, 0, lemmings::kWorldW, lemmings::kWorldH, theme_);
            dirty_ = false;
            upload_terrain_full();
            update_background_texture();
        }
        else
            init_editor_new(lemmings::Theme::Sunset);
        spawn_x_ = custom_.spawn_x;
        spawn_y_ = custom_.spawn_y;
        exit_x_ = custom_.exit_x;
        floor_y_ = custom_.floor_y;
        cursor_x_ = custom_.spawn_x;
        cursor_y_ = custom_.spawn_y - 34.0f;
        cursor_flash_ = 0.0f;
    }

    void leave_editor()
    {
        editor_ = false;
        editor_test_ = false;
        editor_menu_ = false;
        load_level(level_);
    }

    void return_from_test()
    {
        editor_test_ = false;
        editor_ = true;
        editor_menu_ = false;
        theme_ = custom_.theme;
        accent_ = col(theme_accent(theme_));
        world_.cells = custom_.cells;
        world_.rgba.assign(static_cast<std::size_t>(lemmings::kTexW) * lemmings::kTexH * 4, 0);
        lemmings::paint_terrain_rect(world_, 0, 0, lemmings::kWorldW, lemmings::kWorldH, theme_);
        dirty_ = false;
        upload_terrain_full();
        update_background_texture();
        spawn_x_ = custom_.spawn_x;
        spawn_y_ = custom_.spawn_y;
        exit_x_ = custom_.exit_x;
        floor_y_ = custom_.floor_y;
        cursor_x_ = custom_.spawn_x;
        cursor_y_ = custom_.spawn_y - 34.0f;
        lemmings_.clear();
        particles_.clear();
        confetti_.clear();
        paused_ = false;
        modal_ = Modal::none;
        hover_index_ = -1;
        hovered_any_ = false;
        prev_l2_ = prev_r2_ = false;
    }

    void apply_editor_theme()
    {
        custom_.theme = theme_;
        accent_ = col(theme_accent(theme_));
        update_background_texture();
        world_.rgba.assign(static_cast<std::size_t>(lemmings::kTexW) * lemmings::kTexH * 4, 0);
        lemmings::paint_terrain_rect(world_, 0, 0, lemmings::kWorldW, lemmings::kWorldH, theme_);
        dirty_ = false;
        upload_terrain_full();
    }

    void apply_editor_brush(std::uint8_t mat)
    {
        const float bx = cursor_x_, by = cursor_y_;
        const float r = kEditorBrushSizes[editor_brush_index_];
        const int x0 = std::max(0, static_cast<int>(std::floor(bx - r)));
        const int y0 = std::max(0, static_cast<int>(std::floor(by - r)));
        const int x1 = std::min(lemmings::kWorldW - 1, static_cast<int>(std::floor(bx + r)));
        const int y1 = std::min(lemmings::kWorldH - 1, static_cast<int>(std::floor(by + r)));
        bool changed = false;
        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                const float dx = static_cast<float>(x) + 0.5f - bx;
                const float dy = static_cast<float>(y) + 0.5f - by;
                if (dx * dx + dy * dy > r * r)
                    continue;
                if (world_.cell(x, y) != mat)
                {
                    world_.set_cell(x, y, mat);
                    changed = true;
                }
            }
        }
        if (changed)
            mark_dirty(x0, y0, x1 + 1, y1 + 1);
    }

    void start_editor_test(ui::Feedback &feedback)
    {
        custom_.theme = theme_;
        custom_.cells = world_.cells;
        custom_.valid = true;
        editor_ = false;
        editor_test_ = true;
        editor_menu_ = false;
        load_level(kCustomIndex);
        feedback.play(audio::Cue::new_game);
        feedback.rumble(0.2f, 0.1f);
    }

    void update_editor(const InputFrame &input, float dt, ui::Feedback &feedback)
    {
        if (editor_msg_timer_ > 0.0f)
            editor_msg_timer_ = std::max(0.0f, editor_msg_timer_ - dt);
        if (editor_menu_)
        {
            if (input.is_pressed(Action::up) || input.nav == Direction::up)
            {
                editor_menu_index_ = (editor_menu_index_ + 4) % 5;
                feedback.play(audio::Cue::focus);
            }
            else if (input.is_pressed(Action::down) || input.nav == Direction::down)
            {
                editor_menu_index_ = (editor_menu_index_ + 1) % 5;
                feedback.play(audio::Cue::focus);
            }
            if (input.is_pressed(Action::back) || input.is_pressed(Action::menu))
            {
                editor_menu_ = false;
                feedback.play(audio::Cue::modal_close);
                return;
            }
            if (!input.is_pressed(Action::confirm))
                return;
            if (editor_menu_index_ == 0)
            {
                custom_.theme = theme_;
                custom_.cells = world_.cells;
                custom_.valid = true;
                const bool ok = save_custom_file();
                editor_msg_ = ok ? tr("Niveau sauvegarde", "Level saved") : tr("Echec de sauvegarde", "Save failed");
                editor_msg_timer_ = 2.5f;
                editor_menu_ = false;
                feedback.play(ok ? audio::Cue::saved : audio::Cue::error);
            }
            else if (editor_menu_index_ == 1)
            {
                start_editor_test(feedback);
            }
            else if (editor_menu_index_ == 2)
            {
                init_editor_new(theme_);
                spawn_x_ = custom_.spawn_x;
                spawn_y_ = custom_.spawn_y;
                exit_x_ = custom_.exit_x;
                floor_y_ = custom_.floor_y;
                cursor_x_ = custom_.spawn_x;
                cursor_y_ = custom_.spawn_y - 34.0f;
                editor_menu_ = false;
                editor_msg_ = tr("Nouveau niveau", "New level");
                editor_msg_timer_ = 2.0f;
                feedback.play(audio::Cue::new_game);
            }
            else if (editor_menu_index_ == 3)
            {
                toggle_language(feedback);
            }
            else
            {
                custom_.theme = theme_;
                custom_.cells = world_.cells;
                custom_.valid = true;
                save_custom_file();
                leave_editor();
                feedback.play(audio::Cue::modal_close);
            }
            return;
        }
        // Cursor movement.
        float mx = input.stick_x, my = input.stick_y;
        if (input.is_pressed(Action::left) || input.is_held(Action::left) || input.nav == Direction::left)
            mx -= 1.0f;
        if (input.is_pressed(Action::right) || input.is_held(Action::right) || input.nav == Direction::right)
            mx += 1.0f;
        if (input.is_pressed(Action::up) || input.is_held(Action::up) || input.nav == Direction::up)
            my -= 1.0f;
        if (input.is_pressed(Action::down) || input.is_held(Action::down) || input.nav == Direction::down)
            my += 1.0f;
        const float len = std::sqrt(mx * mx + my * my);
        if (len > 0.01f)
        {
            const float sp = (std::abs(input.stick_x) + std::abs(input.stick_y) > 0.01f ? kCursorSpeed
                                                                                        : kPadCursorSpeed) *
                             std::min(1.0f, len);
            cursor_x_ = std::clamp(cursor_x_ + mx / len * sp * dt, 3.0f, kWorldW - 3.0f);
            cursor_y_ = std::clamp(cursor_y_ + my / len * sp * dt, 3.0f, kWorldH - 3.0f);
        }
        // Theme with L2 / R2.
        const bool l2 = input.trigger_l > 0.5f;
        const bool r2 = input.trigger_r > 0.5f;
        if (l2 && !prev_l2_)
        {
            theme_ = static_cast<lemmings::Theme>((static_cast<int>(theme_) - 1 + lemmings::kThemeCount) % lemmings::kThemeCount);
            apply_editor_theme();
            feedback.play(audio::Cue::tab, 0.9f, 0.0f, 0.8f);
        }
        if (r2 && !prev_r2_)
        {
            theme_ = static_cast<lemmings::Theme>((static_cast<int>(theme_) + 1) % lemmings::kThemeCount);
            apply_editor_theme();
            feedback.play(audio::Cue::tab, 1.1f, 0.0f, 0.8f);
        }
        prev_l2_ = l2;
        prev_r2_ = r2;
        if (input.is_pressed(Action::page_prev) || input.is_pressed(Action::page_next))
        {
            const int d = input.is_pressed(Action::page_next) ? 1 : -1;
            editor_tool_ = (editor_tool_ + d + 5) % 5;
            feedback.play(audio::Cue::tick);
        }
        if (input.is_pressed(Action::west))
        {
            editor_brush_index_ = (editor_brush_index_ + 1) % 4;
            feedback.play(audio::Cue::slider, 1.0f, 0.0f, 0.7f);
        }
        if (input.is_pressed(Action::north))
        {
            editor_material_ = (editor_material_ + 1) % 6;
            feedback.play(audio::Cue::slider, 1.15f, 0.0f, 0.7f);
        }
        if (input.is_pressed(Action::menu))
        {
            editor_menu_ = true;
            editor_menu_index_ = 0;
            feedback.play(audio::Cue::modal_open);
            return;
        }
        if (input.is_pressed(Action::touch))
        {
            start_editor_test(feedback);
            return;
        }
        if (editor_tool_ == 0 || editor_tool_ == 1)
        {
            if (input.is_held(Action::confirm) || input.is_pressed(Action::confirm))
                apply_editor_brush(editor_tool_ == 0 ? kEditorMaterials[editor_material_] : lemmings::Air);
        }
        else if (editor_tool_ == 2)
        {
            if (input.is_pressed(Action::confirm))
            {
                custom_.spawn_x = spawn_x_ = std::clamp(cursor_x_, 56.0f, 584.0f);
                custom_.spawn_y = spawn_y_ = std::clamp(cursor_y_, 56.0f, 286.0f);
                feedback.play(audio::Cue::place, 1.0f, 0.0f, 0.8f);
            }
        }
        else if (editor_tool_ == 3)
        {
            if (input.is_pressed(Action::confirm))
            {
                custom_.exit_x = exit_x_ = std::clamp(cursor_x_, 56.0f, 584.0f);
                custom_.floor_y = floor_y_ = std::clamp(cursor_y_, 60.0f, 294.0f);
                feedback.play(audio::Cue::place, 0.9f, 0.0f, 0.8f);
            }
        }
        else
        {
            if (input.is_pressed(Action::confirm))
            {
                custom_.required = custom_.required >= 10 ? 1 : custom_.required + 1;
                feedback.play(audio::Cue::toggle);
            }
        }
    }

    void draw_editor(app::Frame &frame) const
    {
        const_cast<LemmingsGame *>(this)->flush_terrain();
        DrawList &L = frame.scene;
        const Color white = col(0xffffff);
        L.image(bg_tex_, {0.0f, kWorldTop, 1920.0f, kPlayH}, {0, 0, 1, 1}, white);
        draw_sky_fx(L);
        L.image(terrain_tex_, {0.0f, kWorldTop, 1920.0f, kPlayH}, {0, 0, 1, 1}, white);
        draw_scenery(L);
        draw_hatch(L);
        draw_exit(L);
        // Edition grid.
        for (int x = 40; x < lemmings::kWorldW; x += 40)
            L.line(vx(static_cast<float>(x)), vy(0.0f), vx(static_cast<float>(x)), vy(300.0f), 1.2f,
                   col(0xffffff, 0.055f));
        for (int y = 40; y < lemmings::kWorldH; y += 40)
            L.line(vx(0.0f), vy(static_cast<float>(y)), vx(640.0f), vy(static_cast<float>(y)), 1.2f,
                   col(0xffffff, 0.055f));
        // Brush / tool cursor.
        const float cx = vx(cursor_x_), cy = vy(cursor_y_);
        Color cc = accent_;
        if (editor_tool_ == 1)
            cc = col(0xff6b6b);
        else if (editor_tool_ == 2)
            cc = col(0x6fd8ff);
        else if (editor_tool_ == 3)
            cc = col(0xff8fab);
        else if (editor_tool_ == 4)
            cc = col(0x9bffb0);
        const float rad = (editor_tool_ <= 1 ? kEditorBrushSizes[editor_brush_index_] : 8.0f) * kScale;
        L.circle(cx, cy, rad, cc.with_alpha(0.10f));
        L.ring(cx, cy, rad, 2.8f, cc.with_alpha(0.92f));
        L.circle(cx, cy, 3.2f, cc);
        L.line(cx + rad + 6.0f, cy, cx + rad + 18.0f, cy, 2.6f, cc.with_alpha(0.8f));
        if (editor_tool_ == 2)
        {
            const float pulse = 1.0f + 0.1f * std::sin(anim_time_ * 6.0f);
            L.ring(vx(spawn_x_), vy(spawn_y_), 40.0f * pulse, 2.8f, col(0x6fd8ff, 0.7f));
        }
        else if (editor_tool_ == 3)
        {
            const float pulse = 1.0f + 0.1f * std::sin(anim_time_ * 6.0f);
            L.ring(vx(exit_x_), vy(floor_y_ - 20.0f), 40.0f * pulse, 2.8f, col(0xff8fab, 0.7f));
        }
        draw_editor_hud(L);
        if (editor_msg_timer_ > 0.02f && !editor_menu_)
        {
            const float a = std::min(1.0f, editor_msg_timer_ * 1.5f);
            const float w = 360.0f;
            L.rounded_rect({960.0f - w * 0.5f, 102.0f, w, 38.0f}, 19.0f, col(0x122a24, 0.92f * a));
            ui::text(L, fonts_.semibold, editor_msg_, 960.0f, 128.0f, 18.0f, col(0xc8ffd8, a),
                     gfx::Align::center);
        }
        if (editor_menu_)
            draw_editor_menu(frame.overlay);
    }

    void draw_editor_hud(DrawList &L) const
    {
        const Color white = col(0xffffff);
        const Color gold = accent_;
        const Color ink = col(0x1a1428);
        L.gradient_rect({0.0f, 0.0f, 1920.0f, 90.0f}, 0.0f, col(0x0c1428, 0.97f), col(0x080d1b, 0.97f));
        L.gradient_rect_h({0.0f, 87.0f, 1920.0f, 3.0f}, 0.0f, gold.with_alpha(0.8f), col(0x5eead4, 0.55f));
        L.rounded_rect({36.0f, 22.0f, 92.0f, 46.0f}, 13.0f, ink);
        L.gradient_rect({39.0f, 25.0f, 86.0f, 40.0f}, 10.0f, col(0xffe08a), col(0xffb347));
        ui::text(L, fonts_.pixel, "EDIT", 82.0f, 52.0f, 17.0f, col(0x3a2a1a), gfx::Align::center);
        ui::text(L, fonts_.pixel, tr("EDITEUR", "EDITOR"), 146.0f, 54.0f, 24.0f, white);
        char sub[128];
        std::snprintf(sub, sizeof(sub), tr("Theme : %s  ·  Objectif : %d/10  ·  10 lemmings  ·  5:00",
                                           "Theme: %s  ·  Goal: %d/10  ·  10 lemmings  ·  5:00"),
                      theme_name(static_cast<int>(theme_)), std::clamp(custom_.required, 1, 10));
        ui::text(L, fonts_.regular, sub, 370.0f, 72.0f, 15.0f, white.with_alpha(0.62f));
        ui::text(L, fonts_.regular, tr("Creez votre propre tableau puis testez-le !", "Create your own level then test it!"), 370.0f, 50.0f, 15.0f,
                 white.with_alpha(0.45f));
        // Right info cards.
        struct Card { const char *label; char value[24]; };
        Card cards[3];
        cards[0].label = "THEME";
        std::snprintf(cards[0].value, sizeof(cards[0].value), "%s", theme_name(static_cast<int>(theme_)));
        cards[1].label = tr("OUTIL", "TOOL");
        std::snprintf(cards[1].value, sizeof(cards[1].value), "%s", editor_tool_name(editor_tool_));
        cards[2].label = tr("PINCEAU", "BRUSH");
        std::snprintf(cards[2].value, sizeof(cards[2].value), "%.0f", kEditorBrushSizes[editor_brush_index_] * 2.0f);
        const float cw = 184.0f, gap = 12.0f;
        const float sx0 = 1920.0f - 36.0f - (cw * 3.0f + gap * 2.0f);
        for (int i = 0; i < 3; ++i)
        {
            const float x = sx0 + i * (cw + gap);
            L.rounded_rect({x, 12.0f, cw, 66.0f}, 16.0f, col(0x111a30, 0.92f));
            L.bordered_rect({x, 12.0f, cw, 66.0f}, 16.0f, Color{0, 0, 0, 0}, 1.6f, gold.with_alpha(0.45f));
            ui::text(L, fonts_.semibold, cards[i].label, x + 18.0f, 34.0f, 11.5f, gold.with_alpha(0.95f),
                     gfx::Align::left, 1.0f);
            ui::text(L, fonts_.semibold, cards[i].value, x + 18.0f, 62.0f, 22.0f, white);
        }
        // Bottom bar.
        L.gradient_rect({0.0f, 990.0f, 1920.0f, 90.0f}, 0.0f, col(0x080d1b, 0.97f), col(0x0d1529, 0.97f));
        L.gradient_rect_h({0.0f, 990.0f, 1920.0f, 3.0f}, 0.0f, col(0x5eead4, 0.5f), gold.with_alpha(0.75f));
        char line1[192];
        if (editor_tool_ == 0 || editor_tool_ == 1)
            std::snprintf(line1, sizeof(line1), tr("OUTIL : %s   ·   MATERIAU : %s   ·   PINCEAU : %.0f",
                                                   "TOOL: %s   ·   MATERIAL: %s   ·   BRUSH: %.0f"),
                          editor_tool_name(editor_tool_), editor_material_name(editor_material_),
                          kEditorBrushSizes[editor_brush_index_] * 2.0f);
        else if (editor_tool_ == 4)
            std::snprintf(line1, sizeof(line1), tr("OUTIL : OBJECTIF   ·   Croix : passer de 1 a 10 lemmings a sauver",
                                                    "TOOL: GOAL   ·   Cross: cycle 1 to 10 lemmings to save"));
        else
            std::snprintf(line1, sizeof(line1), tr("OUTIL : %s   ·   Croix : placer au reticule",
                                                   "TOOL: %s   ·   Cross: place at cursor"),
                          editor_tool_name(editor_tool_));
        ui::text(L, fonts_.semibold, line1, 34.0f, 1032.0f, 20.0f, gold, gfx::Align::left, 0.5f);
        ui::text(L, fonts_.regular,
                 tr("Stick : deplacer  ·  Croix : appliquer  ·  L1/R1 : outil  ·  Carre : pinceau  ·  Triangle : materiau  ·  L2/R2 : theme  ·  Toucher : tester  ·  Options : menu",
                    "Stick: move  ·  Cross: apply  ·  L1/R1: tool  ·  Square: brush  ·  Triangle: material  ·  L2/R2: theme  ·  Touchpad: test  ·  Options: menu"),
                 34.0f, 1062.0f, 15.0f, white.with_alpha(0.62f));
    }

    void draw_editor_menu(DrawList &L) const
    {
        const float t = std::min(1.0f, modal_t_ / 0.2f);
        (void)t;
        L.rounded_rect({0.0f, 0.0f, 1920.0f, 1080.0f}, 0.0f, col(0x060a18, 0.62f));
        const Rect panel{590.0f, 170.0f, 740.0f, 700.0f};
        L.shadow({panel.x + 10.0f, panel.y + 26.0f, panel.w - 20.0f, panel.h}, 32.0f, 60.0f,
                 col(0x000000, 0.55f));
        L.gradient_rect(panel, 32.0f, col(0x17223c), col(0x0b1224));
        L.bordered_rect(panel, 32.0f, Color{0, 0, 0, 0}, 2.4f, accent_.with_alpha(0.55f));
        ui::text(L, fonts_.pixel, tr("EDITEUR", "EDITOR"), 960.0f, panel.y + 74.0f, 28.0f, accent_, gfx::Align::center);
        ui::text(L, fonts_.regular, tr("Sauvegardez, testez ou recommencez", "Save, test or start over"), 960.0f, panel.y + 112.0f, 19.0f,
                 col(0xffffff, 0.6f), gfx::Align::center);
        const char *kItems[5] = {tr("Sauvegarder", "Save"), tr("Tester le niveau", "Test level"),
                                 tr("Nouveau niveau", "New level"),
                                 tr("Passer en anglais", "Switch to French"),
                                 tr("Quitter l'editeur", "Quit editor")};
        for (int i = 0; i < 5; ++i)
        {
            const Rect r{panel.x + 90.0f, panel.y + 146.0f + i * 86.0f, panel.w - 180.0f, 68.0f};
            const bool sel = editor_menu_index_ == i;
            if (sel)
            {
                L.glow({r.x - 12.0f, r.y - 10.0f, r.w + 24.0f, r.h + 20.0f}, 20.0f, 30.0f,
                       accent_.with_alpha(0.24f));
                L.gradient_rect(r, 20.0f, mix(accent_, col(0xffffff), 0.2f), accent_);
            }
            else
            {
                L.rounded_rect(r, 20.0f, col(0x1a2744, 0.85f));
                L.bordered_rect(r, 20.0f, Color{0, 0, 0, 0}, 1.8f, col(0xffffff, 0.12f));
            }
            ui::text(L, fonts_.semibold, kItems[i], 960.0f, r.y + 44.0f, 25.0f,
                     sel ? col(0x201810) : col(0xffffff, 0.9f), gfx::Align::center);
        }
        const ui::Hint kHints[] = {
            {ui::Button::dpad, tr("Choisir", "Select")},
            {ui::Button::cross, tr("Valider", "Confirm")},
            {ui::Button::circle, tr("Retour", "Back")},
        };
        ui::HintLayout hl;
        hl.size = 34.0f;
        hl.text_size = 20.0f;
        hl.cy = panel.y + panel.h - 42.0f;
        hl.item_gap = 34.0f;
        hl.font = &fonts_.semibold;
        const float w = ui::measure_hints(fonts_, kHints, 3, hl);
        ui::draw_hints(L, fonts_, ui::GlyphStyle::dark(), kHints, 3, 960.0f - w * 0.5f, false, hl);
    }

    // --------------------------------------------------------------- members
    bool english_ = false;
    const ui::Fonts &fonts_;
    lemmings::World world_;
    GLuint bg_tex_ = 0;
    GLuint terrain_tex_ = 0;
    bool dirty_ = false;
    int dirty_x0_ = 0, dirty_y0_ = 0, dirty_x1_ = 0, dirty_y1_ = 0;

    std::vector<Lemming> lemmings_;
    std::vector<Particle> particles_;
    std::vector<Particle> confetti_;
    int spawned_ = 0;
    int saved_ = 0;
    int skills_[kSkillCount] = {};
    int selected_skill_ = 7;
    int level_ = 0;
    lemmings::Theme theme_ = lemmings::Theme::Sunset;
    Color accent_ = Color::rgb(0xffc857);
    float spawn_x_ = 325.0f;
    float spawn_y_ = 76.0f;
    float exit_x_ = 520.0f;
    float floor_y_ = 250.0f;
    lemmings::LevelDef def_{};
    CustomLevel custom_{};
    std::vector<Flower> flowers_;
    std::vector<Vine> vines_;
    std::vector<Icicle> icicles_;
    // Editor state.
    bool editor_ = false;
    bool editor_test_ = false;
    bool editor_menu_ = false;
    int editor_tool_ = 0;      // 0 paint, 1 erase, 2 spawn, 3 exit, 4 objective
    int editor_material_ = 1;  // index in kEditorMaterials
    int editor_brush_index_ = 2;
    int editor_menu_index_ = 0;
    float editor_msg_timer_ = 0.0f;
    std::string editor_msg_;
    bool prev_l2_ = false;
    bool prev_r2_ = false;
    int hover_index_ = -1;
    bool hovered_any_ = false;
    float time_left_ = 300.0f;
    float spawn_timer_ = 0.5f;
    float accum_ = 0.0f;
    float anim_time_ = 0.0f;
    float hatch_pulse_ = 0.0f;
    float cursor_x_ = 325.0f;
    float cursor_y_ = 122.0f;
    float cursor_flash_ = 0.0f;
    float speed_ = 1.0f;
    float modal_t_ = 0.0f;
    float dig_sound_timer_ = 0.0f;
    float ambient_timer_ = 0.0f;
    float flash_text_ = 0.0f;
    bool paused_ = false;
    Modal modal_ = Modal::none;
    int menu_index_ = 0;
};

} // namespace

std::unique_ptr<app::Concept> make_lemmings(app::Context &context)
{
    return std::make_unique<LemmingsGame>(context);
}

bool lemmings_quit_requested()
{
    return g_quit_requested;
}
} // namespace hui::concepts
