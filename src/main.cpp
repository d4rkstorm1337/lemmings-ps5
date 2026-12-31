// Lemmings PS5 - application native PS5 (OpenGL + DualSense).
#include "app/shell.hpp"
#include "audio/cues.hpp"
#include "audio/mixer.hpp"
#include "audio/music.hpp"
#include "core/dualsense.hpp"
#include "core/input.hpp"
#include "core/save_file.hpp"
#include "core/settings.hpp"
#include "core/version.hpp"
#include "demo/catalog.hpp"
#include "embedded_assets.hpp"
#include "concepts/concepts.hpp"
#include "gfx/renderer.hpp"
#include "platform/ps5/audio_out.hpp"
#include "platform/ps5/display_egl.hpp"
#include "platform/ps5/pad.hpp"
#include "platform/ps5/system.hpp"
#include "ui/fonts.hpp"

#include <GL/glcorearb.h>
#include <array>
#include <cerrno>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace
{
constexpr const char *kAssets = "/app0/assets";
constexpr const char *kDataRoot = "/download0/lemmings-ps5";

[[noreturn]] void park_with(const char *message)
{
    hui::sys::log("[LEMMINGS] fatal: %s", message);
    for (int i = 0; i < 6; ++i)
    {
        hui::sys::notify("Lemmings PS5 : %s", message);
        hui::sys::sleep_us(1500000);
    }
    hui::sys::park();
}

bool open_display(hui::ps5::Display &display, int *resolution)
{
    using hui::Settings;
    const Settings::Resolution &mode = Settings::kResolutions[*resolution];
    if (display.open(mode.width, mode.height))
    {
        hui::sys::log("[LEMMINGS] display %dx%d", display.width(), display.height());
        return true;
    }
    if (*resolution == 0)
        return false;
    hui::sys::log("[LEMMINGS] display mode %s failed, fallback 1080p", mode.label);
    *resolution = 0;
    return display.open(Settings::kResolutions[0].width, Settings::kResolutions[0].height);
}

char g_font_error[256] = {};

struct EmbeddedBlob
{
    const unsigned char *data = nullptr;
    std::size_t size = 0;
};

EmbeddedBlob embedded_font(const char *name)
{
    using namespace embedded_assets;
    if (std::strcmp(name, "inter-regular.huifont") == 0)
        return {kFontInterRegular, kFontInterRegularSize};
    if (std::strcmp(name, "inter-semibold.huifont") == 0)
        return {kFontInterSemibold, kFontInterSemiboldSize};
    if (std::strcmp(name, "montserrat-medium.huifont") == 0)
        return {kFontMontserrat, kFontMontserratSize};
    if (std::strcmp(name, "dejavu-sans-mono.huifont") == 0)
        return {kFontMono, kFontMonoSize};
    if (std::strcmp(name, "press-start-2p.huifont") == 0 ||
        std::strcmp(name, "patrick-hand.huifont") == 0 ||
        std::strcmp(name, "dejavu-serif.huifont") == 0)
        return {kFontInterRegular, kFontInterRegularSize};
    return {};
}

bool load_font(hui::gfx::Renderer &renderer, const char *name, hui::gfx::Font *font,
               hui::ui::FontRef *ref)
{
    std::string data;
    const std::string path = std::string(kAssets) + "/fonts/" + name;
    if (!hui::save::read_file(path, &data))
    {
        const int error = errno;
        const EmbeddedBlob blob = embedded_font(name);
        if (blob.data == nullptr)
        {
            hui::sys::log("[LEMMINGS] font %s read failed errno=%d (%s)", name, error,
                          path.c_str());
            std::snprintf(g_font_error, sizeof(g_font_error), "police %s introuvable", name);
            return false;
        }
        data.assign(reinterpret_cast<const char *>(blob.data), blob.size);
        hui::sys::log("[LEMMINGS] font %s: police embarquee utilisee (errno=%d)", name, error);
    }
    if (!font->load(data))
    {
        hui::sys::log("[LEMMINGS] font %s parse failed: %s", name, font->error().c_str());
        std::snprintf(g_font_error, sizeof(g_font_error), "police %s illisible", name);
        return false;
    }
    ref->font = font;
    ref->texture = renderer.batch().create_font_texture(*font);
    return true;
}
} // namespace

int main()
{
    using namespace hui;
    const auto launch_started = sys::monotonic_us();
    sys::log("[LEMMINGS] entry");
    if (!save::ensure_directory(kDataRoot))
        sys::log("[LEMMINGS] warning: impossible de creer %s", kDataRoot);

    const Settings saved = app::Shell::load_settings(kDataRoot);
    int resolution = ps5::Display::supports_display_modes() ? saved.resolution : 0;
    ps5::Display display;
    if (!open_display(display, &resolution))
        park_with("initialisation affichage EGL impossible");

    gfx::Renderer renderer;
    if (!renderer.init())
        park_with("initialisation rendu OpenGL impossible");

    gfx::Font regular;
    gfx::Font semibold;
    gfx::Font display_font;
    gfx::Font mono;
    gfx::Font pixel;
    gfx::Font hand;
    gfx::Font serif;
    ui::Fonts fonts;
    if (!load_font(renderer, "inter-regular.huifont", &regular, &fonts.regular))
        park_with(g_font_error);
    if (!load_font(renderer, "inter-semibold.huifont", &semibold, &fonts.semibold))
        park_with(g_font_error);
    if (!load_font(renderer, "montserrat-medium.huifont", &display_font, &fonts.display))
        park_with(g_font_error);
    if (!load_font(renderer, "dejavu-sans-mono.huifont", &mono, &fonts.mono))
        park_with(g_font_error);
    if (!load_font(renderer, "press-start-2p.huifont", &pixel, &fonts.pixel))
        park_with(g_font_error);
    if (!load_font(renderer, "patrick-hand.huifont", &hand, &fonts.hand))
        park_with(g_font_error);
    if (!load_font(renderer, "dejavu-serif.huifont", &serif, &fonts.serif))
        park_with(g_font_error);
    for (auto *face : {&semibold, &display_font, &mono, &pixel, &hand, &serif})
        face->add_fallback(&regular, fonts.regular.texture);

    demo::Catalog catalog;
    ps5::Pad pad;
    const bool pad_open = pad.open();
    sys::log("[LEMMINGS] pad open=%d", pad_open ? 1 : 0);
    InputTracker tracker;
    InputSettings input_settings = tracker.settings();
    input_settings.swap_confirm = saved.swap_confirm;
    tracker.set_settings(input_settings);

    audio::Mixer mixer;
    mixer.set_bus_gain(audio::Bus::sfx, Settings::gain(saved.sfx_volume));
    mixer.set_bus_gain(audio::Bus::ui, Settings::gain(saved.ui_volume));
    audio::MusicPlayer music;
    const int tracks = music.init(mixer, std::string(kAssets) + "/audio/music",
                                  static_cast<std::uint64_t>(sys::monotonic_us()));
    sys::log("[LEMMINGS] music songs=%d", tracks);
    mixer.set_bus_gain(audio::Bus::music, Settings::gain(saved.music_volume));
    ps5::AudioOut audio_out;
    const bool audio_started = audio_out.start(mixer);
    sys::log("[LEMMINGS] audio start=%d", audio_started ? 1 : 0);
    audio::SoundBank sounds;
    const auto bank = sounds.load(std::string(kAssets) + "/audio/sfx");
    sys::log("[LEMMINGS] sounds files=%d rejected=%d", bank.files, bank.rejected);

    app::Shell shell(fonts, catalog, kDataRoot, renderer.glass_texture(), nullptr,
                     std::string_view{});
    const std::string version = release_version(read_content_version("/app0/sce_sys/param.json"));
    shell.set_version(version);
    sys::log("[LEMMINGS] version %s designs=%zu", version.empty() ? "inconnue" : version.c_str(),
             shell.concept_count());

    std::int64_t last_frame_start = sys::monotonic_us();
    std::uint64_t frames = 0;
    PadSample samples[64];
    for (;;)
    {
        const std::int64_t now = sys::monotonic_us();
        float dt = frames == 0 ? 1.0f / 60.0f
                               : static_cast<float>(now - last_frame_start) / 1e6f;
        last_frame_start = now;
        if (dt > 0.05f)
            dt = 0.05f;
        const std::size_t count = pad.read(samples);
        InputFrame input = tracker.update(std::span<const PadSample>(samples, count), now);
        input.profile = 0;
        input.players[0] = {input.connected, input.pressed, input.nav, pad.user()};

        shell.update(input, dt);
        if (shell.take_settings_changed())
        {
            const Settings &settings = shell.settings();
            mixer.set_bus_gain(audio::Bus::sfx, Settings::gain(settings.sfx_volume));
            mixer.set_bus_gain(audio::Bus::ui, Settings::gain(settings.ui_volume));
            mixer.set_bus_gain(audio::Bus::music, Settings::gain(settings.music_volume));
            InputSettings updated = tracker.settings();
            updated.swap_confirm = settings.swap_confirm;
            tracker.set_settings(updated);
        }
        const app::Feedback &feedback = shell.feedback();
        for (const audio::CueEvent &event : feedback.cues)
            sounds.play(mixer, event.set == audio::SoundSet::count ? shell.sound_set() : event.set,
                        event);
        pad.tick(dt);
        if (!shell.settings().haptics || !input.connected || input.intercepted ||
            input.focus_lost)
        {
            pad.silence();
        }
        else if (feedback.rumble_strength > 0.0f)
        {
            pad.rumble(feedback.rumble_strength, feedback.rumble_seconds);
        }
        if (shell.settings().light_bar)
        {
            const gfx::Color accent = shell.accent();
            pad.set_light_bar(static_cast<std::uint8_t>(accent.r * 255.0f),
                              static_cast<std::uint8_t>(accent.g * 255.0f),
                              static_cast<std::uint8_t>(accent.b * 255.0f));
        }

        music.pump(dt);
        shell.compose(renderer);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        renderer.present(0, display.width(), display.height());
        if (!display.swap())
            park_with("swap EGL impossible");
        ++frames;
        if (frames == 1)
        {
            sys::hide_splash_screen();
            sys::log("[LEMMINGS] ready first-frame=%lld us",
                     static_cast<long long>(sys::monotonic_us() - launch_started));
        }
        if (concepts::lemmings_quit_requested())
        {
            sys::log("[LEMMINGS] quit requested by UI at frame %llu",
                     static_cast<unsigned long long>(frames));
            break;
        }
    }
    pad.close();
    sys::quit();
}
