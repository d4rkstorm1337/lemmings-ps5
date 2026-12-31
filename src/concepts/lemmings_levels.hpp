// Lemmings PS5 - the 30 built-in levels (data shared by gameplay and terrain builder).
#pragma once

#include "concepts/lemmings_art.hpp"

#include <array>
#include <cstdint>

namespace lemmings
{
struct LevelDef
{
    const char *title;
    const char *subtitle;
    Theme theme;
    std::uint32_t accent;
    int skills[8]; // climber, floater, bomber, blocker, builder, basher, miner, digger
    int total;
    int required;
    float time_limit;
    float spawn_interval;
    float spawn_x;
    float spawn_y;
    float exit_x;
    float floor_y;
    int default_skill;
    // 0..3: hand-built original layouts, 4: dig arch, 5: bash multi-wall (+pit),
    // 6: double dig (+pit), 7: floater drop, 8: custom/editor cells, 9: dig chimney.
    int layout;
    float p[12];
};

constexpr LevelDef make_level(const char *title, const char *subtitle, Theme theme,
                             std::uint32_t accent, std::array<int, 8> skills, int total, int required,
                             float time_limit, float spawn_x, float spawn_y, float exit_x,
                             float floor_y, int default_skill, int layout,
                             std::array<float, 12> p = {},
                             float spawn_interval = 1.25f)
{
    LevelDef d{};
    d.title = title;
    d.subtitle = subtitle;
    d.theme = theme;
    d.accent = accent;
    for (int i = 0; i < 8; ++i)
        d.skills[i] = skills[static_cast<std::size_t>(i)];
    for (int i = 0; i < 12; ++i)
        d.p[i] = p[static_cast<std::size_t>(i)];
    d.total = total;
    d.required = required;
    d.time_limit = time_limit;
    d.spawn_interval = spawn_interval;
    d.spawn_x = spawn_x;
    d.spawn_y = spawn_y;
    d.exit_x = exit_x;
    d.floor_y = floor_y;
    d.default_skill = default_skill;
    d.layout = layout;
    return d;
}

constexpr int kBuiltinLevelCount = 30;

constexpr LevelDef kBuiltinLevels[kBuiltinLevelCount] = {
    // 01 - tutorial: one clean dig, but every lemming must be saved.
    make_level("JUST DIG!", "Niveau 1 · Creusez le pont et sauvez tout le monde !", Theme::Sunset,
               0xffc857, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 325.0f, 76.0f, 520.0f, 250.0f, 7, 0,
               {}, 1.0f),
    // 02 - ice chimney: rock shelf, one narrow snow window.
    make_level("FROSTY CAVERN", "Niveau 2 · Trouvez la seule chemise de glace !", Theme::Ice,
               0x8fdcff, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 9, 150.0f, 185.0f, 86.0f, 525.0f, 258.0f, 7, 9,
               {146, 38, 404, 238, 26}, 1.0f),
    // 03 - dirt double wall then blocker before the lava pit.
    make_level("CAVERNE FEUILLEE", "Niveau 3 · Deux murs a casser puis bloquez avant la lave !",
               Theme::Dirt, 0xb9f06a, {0, 0, 0, 1, 0, 2, 0, 0}, 10, 9, 210.0f, 150.0f, 80.0f, 115.0f,
               260.0f, 5, 5, {142, 38, 462, 296, 64, 68, 2, 546, 580}, 0.95f),
    // 04 - brick chimney.
    make_level("CHATEAU DE BRIQUES", "Niveau 4 · Une seule chemise de briques a percer !",
               Theme::Brick, 0xff9a6b, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 180.0f, 90.0f,
               520.0f, 258.0f, 7, 9, {150, 38, 400, 238, 26}, 0.95f),
    // 05 - desert double dig, tight stock.
    make_level("SABLES MOUVANTS", "Niveau 5 · Deux puits, deux creuseurs, zero erreur !",
               Theme::Desert, 0xffc56b, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 175.0f, 58.0f,
               525.0f, 262.0f, 7, 6, {112, 34, 376, 172, 34, 446}, 0.9f),
    // 06 - desert double dig + lava pit + blocker.
    make_level("PUITS DU PHARAON", "Niveau 6 · Creusez deux puits puis bloquez la lave !",
               Theme::Desert, 0xffcf6b, {0, 0, 0, 1, 0, 0, 0, 2}, 10, 9, 240.0f, 170.0f, 58.0f,
               110.0f, 260.0f, 7, 6, {112, 34, 352, 170, 34, 420, 500, 536}, 0.9f),
    // 07 - faster floater drop, exact umbrellas.
    make_level("OASIS PERDUE", "Niveau 7 · Huit ombrelles pour huit lemmings !", Theme::Desert,
               0x9fe8c0, {0, 8, 0, 0, 0, 0, 0, 0}, 10, 8, 150.0f, 128.0f, 56.0f, 525.0f, 260.0f, 1, 7,
               {108, 36, 400}, 0.9f),
    // 08 - desert double wall, exact bashers.
    make_level("TEMPETE DE SABLE", "Niveau 8 · Deux murs de gres, deux casseurs !", Theme::Desert,
               0xffb347, {0, 0, 0, 0, 0, 2, 0, 0}, 10, 9, 150.0f, 155.0f, 83.0f, 525.0f, 260.0f, 5, 5,
               {145, 38, 458, 305, 66, 70, 2}, 0.95f),
    // 09 - desert chimney.
    make_level("MIRAGE", "Niveau 9 · Une chemise de sable dans le gres !", Theme::Desert, 0xffd27a,
               {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 175.0f, 84.0f, 520.0f, 258.0f, 7, 9,
               {142, 38, 398, 232, 26}, 0.9f),
    // 10 - sea double dig, exact stock.
    make_level("LAGON TURQUOISE", "Niveau 10 · Deux puits dans le recif, sans erreur !",
               Theme::Sea, 0x5eead4, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 168.0f, 60.0f, 525.0f,
               262.0f, 7, 6, {114, 34, 366, 172, 34, 436}, 0.9f),
    // 11 - sea double dig + lava pit + blocker.
    make_level("FOSSE MARINE", "Niveau 11 · Creusez jusqu'au fond puis bloquez la lave !",
               Theme::Sea, 0x6fd8ff, {0, 0, 0, 1, 0, 0, 0, 2}, 10, 9, 240.0f, 165.0f, 60.0f,
               110.0f, 262.0f, 7, 6, {114, 34, 348, 172, 34, 414, 496, 532}, 0.9f),
    // 12 - sea three walls, exact bashers.
    make_level("RECIF CORALLIEN", "Niveau 12 · Trois murs de corail a casser !", Theme::Sea,
               0xff9de2, {0, 0, 0, 0, 0, 3, 0, 0}, 10, 9, 180.0f, 150.0f, 82.0f, 545.0f, 260.0f, 5, 5,
               {142, 38, 520, 250, 62, 76, 3}, 0.9f),
    // 13 - sea floater, 9 umbrellas.
    make_level("PLAGE DES SIRENES", "Niveau 13 · Neuf ombrelles, neuf survivants !", Theme::Sea,
               0x9ff4ff, {0, 9, 0, 0, 0, 0, 0, 0}, 10, 9, 150.0f, 128.0f, 58.0f, 520.0f, 262.0f, 1, 7,
               {110, 36, 410}, 0.85f),
    // 14 - mountain chimney.
    make_level("PIC ENNEIGE", "Niveau 14 · Percez la seule chemise de neige !", Theme::Mountain,
               0xbfe4ff, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 182.0f, 88.0f, 520.0f, 258.0f, 7, 9,
               {146, 38, 406, 240, 26}, 0.9f),
    // 15 - mountain double wall, exact bashers.
    make_level("COL DU VENT", "Niveau 15 · Deux parois de granit, deux casseurs !",
               Theme::Mountain, 0xd7ecff, {0, 0, 0, 0, 0, 2, 0, 0}, 10, 10, 150.0f, 160.0f, 84.0f,
               525.0f, 260.0f, 5, 5, {144, 38, 452, 300, 68, 70, 2}, 0.9f),
    // 16 - mountain double dig + lava pit + blocker.
    make_level("VALLEE PERDUE", "Niveau 16 · Deux etages a creuser puis bloquez la lave !",
               Theme::Mountain, 0x9fc4ef, {0, 0, 0, 1, 0, 0, 0, 2}, 10, 9, 240.0f, 165.0f, 62.0f,
               110.0f, 262.0f, 7, 6, {116, 34, 350, 172, 34, 416, 498, 534}, 0.88f),
    // 17 - mountain floater, all ten.
    make_level("CHUTE LIBRE", "Niveau 17 · Dix ombrelles, aucun droit a l'erreur !",
               Theme::Mountain, 0xcfe8ff, {0, 10, 0, 0, 0, 0, 0, 0}, 10, 10, 150.0f, 135.0f, 60.0f,
               525.0f, 262.0f, 1, 7, {112, 36, 400}, 0.85f),
    // 18 - jungle double dig, exact stock.
    make_level("LIANES SUSPENDUES", "Niveau 18 · Deux puits dans la canopee, sans faute !",
               Theme::Jungle, 0xb9f06a, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 165.0f, 60.0f,
               525.0f, 262.0f, 7, 6, {114, 34, 360, 172, 34, 428}, 0.9f),
    // 19 - jungle chimney.
    make_level("TEMPLE OUBLIE", "Niveau 19 · Une chemise de terre dans la pierre !",
               Theme::Jungle, 0xd9c27a, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 178.0f, 86.0f,
               520.0f, 258.0f, 7, 9, {146, 38, 396, 228, 26}, 0.88f),
    // 20 - jungle three walls, exact bashers.
    make_level("MARAIS DES FEUILLES", "Niveau 20 · Trois murs de racines a casser !",
               Theme::Jungle, 0x9be28a, {0, 0, 0, 0, 0, 3, 0, 0}, 10, 10, 180.0f, 150.0f, 80.0f,
               545.0f, 260.0f, 5, 5, {142, 38, 528, 245, 62, 74, 3}, 0.88f),
    // 21 - jungle floater, 8 umbrellas.
    make_level("CANOPEE", "Niveau 21 · Huit ombrelles pour huit lemmings !", Theme::Jungle,
               0xc8f77a, {0, 8, 0, 0, 0, 0, 0, 0}, 10, 8, 150.0f, 128.0f, 56.0f, 525.0f, 260.0f, 1, 7,
               {108, 36, 396}, 0.85f),
    // 22 - sunset double dig + pit + blocker.
    make_level("CREPUSCULE", "Niveau 22 · Deux corniches a creuser puis bloquez la lave !",
               Theme::Sunset, 0xffb36b, {0, 0, 0, 1, 0, 0, 0, 2}, 10, 9, 240.0f, 172.0f, 58.0f,
               110.0f, 260.0f, 7, 6, {112, 34, 356, 170, 34, 424, 498, 534}, 0.88f),
    // 23 - sunset double wall + pit + blocker.
    make_level("LE GRAND ARBRE", "Niveau 23 · Deux murs a casser puis bloquez avant la lave !",
               Theme::Sunset, 0xffa94d, {0, 0, 0, 1, 0, 2, 0, 0}, 10, 9, 230.0f, 150.0f, 80.0f,
               110.0f, 258.0f, 5, 5, {140, 38, 430, 292, 64, 68, 2, 500, 536}, 0.9f),
    // 24 - ice three walls, exact bashers.
    make_level("IGLOO PERDU", "Niveau 24 · Trois murs de glace a casser !", Theme::Ice, 0xa9e8ff,
               {0, 0, 0, 0, 0, 3, 0, 0}, 10, 10, 180.0f, 150.0f, 82.0f, 545.0f, 258.0f, 5, 5,
               {142, 38, 528, 244, 66, 72, 3}, 0.88f),
    // 25 - ice double dig.
    make_level("BLIZZARD", "Niveau 25 · Deux glaciers a traverser, deux creuseurs !", Theme::Ice,
               0xbfe9ff, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 165.0f, 60.0f, 525.0f, 262.0f, 7, 6,
               {114, 34, 366, 172, 34, 434}, 0.88f),
    // 26 - ice floater, 9 umbrellas.
    make_level("PATINOIRE", "Niveau 26 · Neuf ombrelles au-dessus de la glace !", Theme::Ice,
               0x8fdcff, {0, 9, 0, 0, 0, 0, 0, 0}, 10, 9, 150.0f, 130.0f, 58.0f, 520.0f, 262.0f, 1, 7,
               {110, 36, 400}, 0.85f),
    // 27 - brick double dig + lava pit + blocker.
    make_level("DONJON", "Niveau 27 · Deux etages du donjon puis bloquez la lave !",
               Theme::Brick, 0xff9a6b, {0, 0, 0, 1, 0, 0, 0, 2}, 10, 9, 240.0f, 165.0f, 60.0f,
               110.0f, 262.0f, 7, 6, {114, 34, 352, 172, 34, 418, 496, 532}, 0.88f),
    // 28 - brick three walls, exact bashers.
    make_level("MACHICOLIS", "Niveau 28 · Trois murs du chateau a casser !", Theme::Brick,
               0xffb38a, {0, 0, 0, 0, 0, 3, 0, 0}, 10, 10, 180.0f, 150.0f, 80.0f, 545.0f, 260.0f, 5, 5,
               {142, 38, 530, 244, 64, 74, 3}, 0.88f),
    // 29 - brick floater, all ten.
    make_level("TOUR DE GUET", "Niveau 29 · Dix ombrelles depuis la tour !", Theme::Brick,
               0xff8f6b, {0, 10, 0, 0, 0, 0, 0, 0}, 10, 10, 150.0f, 138.0f, 60.0f, 522.0f, 262.0f, 1, 7,
               {112, 36, 402}, 0.85f),
    // 30 - dirt double dig, exact stock.
    make_level("RIVIERE SOUTERRAINE", "Niveau 30 · Deux puits dans la voute, sans faute !",
               Theme::Dirt, 0xb9f06a, {0, 0, 0, 0, 0, 0, 0, 2}, 10, 10, 150.0f, 168.0f, 62.0f,
               525.0f, 262.0f, 7, 6, {116, 34, 362, 172, 34, 430}, 0.86f),
};

constexpr const char *kEnglishTitles[kBuiltinLevelCount] = {
    "JUST DIG!", "FROSTY CAVERN", "LEAFY CAVERN", "BRICK CASTLE", "SHIFTING SANDS",
    "WELL OF THE PHARAOH", "LOST OASIS", "SANDSTORM", "MIRAGE", "TURQUOISE LAGOON",
    "OCEAN TRENCH", "CORAL REEF", "MERMAID BEACH", "SNOWY PEAK", "WINDY PASS",
    "LOST VALLEY", "FREE FALL", "HANGING VINES", "FORGOTTEN TEMPLE", "LEAF MARSH",
    "CANOPY", "TWILIGHT", "THE GREAT TREE", "LOST IGLOO", "BLIZZARD", "ICE RINK",
    "DUNGEON", "MACHICOLIS", "WATCHTOWER", "UNDERGROUND RIVER",
};

constexpr const char *kEnglishSubtitles[kBuiltinLevelCount] = {
    "Level 1 · Dig through and save everyone!",
    "Level 2 · Find the only ice window!",
    "Level 3 · Break two walls then block the lava pit!",
    "Level 4 · Only one brick window can be dug!",
    "Level 5 · Two shafts, two diggers, no mistakes!",
    "Level 6 · Dig two shafts then block the lava!",
    "Level 7 · Eight umbrellas for eight lemmings!",
    "Level 8 · Two sandstone walls, two bashers!",
    "Level 9 · A single sand window in the rock!",
    "Level 10 · Two shafts in the reef, no mistakes!",
    "Level 11 · Dig to the bottom then block the lava!",
    "Level 12 · Three coral walls to break!",
    "Level 13 · Nine umbrellas, nine survivors!",
    "Level 14 · Find the only snow window!",
    "Level 15 · Two granite walls, two bashers!",
    "Level 16 · Dig two levels then block the lava!",
    "Level 17 · Ten umbrellas, no room for error!",
    "Level 18 · Two shafts in the canopy, no mistakes!",
    "Level 19 · A single earth window in the stone!",
    "Level 20 · Three root walls to break!",
    "Level 21 · Eight umbrellas for eight lemmings!",
    "Level 22 · Dig two ledges then block the lava!",
    "Level 23 · Break two walls then block the lava!",
    "Level 24 · Three ice walls to break!",
    "Level 25 · Two glaciers to cross, two diggers!",
    "Level 26 · Nine umbrellas above the ice!",
    "Level 27 · Two dungeon floors then block the lava!",
    "Level 28 · Three castle walls to break!",
    "Level 29 · Ten umbrellas from the tower!",
    "Level 30 · Two shafts in the vault, no mistakes!",
};
} // namespace lemmings
