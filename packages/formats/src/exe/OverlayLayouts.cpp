#include <ExeOverlayTables.hpp>

#include <array>

namespace dwe::formats::exe {
namespace {

// US addresses: dw_decomp config/us/symbols_fish.txt, symbols_std.txt, symbols_vs.txt,
// symbols_trn.txt, symbols_trn2.txt, symbols_btl.txt and symbols.txt (the small tables in the
// executable). Counts: the array declarations in src/fish/fish.c, src/std/std_main.c and
// std_setup.c, src/vs/vs_scene.c and vs_camera.c, src/trn/trn_reward.c, trn_hud.c and trn_slots.c
// and their trn2 copies, and src/btl/battle_effect.c.
constexpr std::array OverlayLayoutList = {
    OverlayTablesLayout{
        .version = "us",
        .fishing = {.baitChances = {.address = 0x8007A1F4, .count = 6},
                    .biteChances = {.address = 0x8007A3EC, .count = 200},
                    .biteKinds = 6,
                    .biteRows = 33,
                    .firstBiteDepth = 0x26,
                    .kinds = {.address = 0x8007AA28, .count = 7},
                    .maps = {.address = 0x8007AAD0, .count = 2},
                    .spotsPerMap = 6,
                    .shorelines = {ShorelineLocation{.points = {.address = 0x8007A890, .count = 16},
                                                     .axis = 'x',
                                                     .waterTest = 0x800797C8},
                                   ShorelineLocation{.points = {.address = 0x8007A9B0, .count = 7},
                                                     .axis = 'y',
                                                     .waterTest = 0x80079820}}},
        .stadium = {.opponentBaseStats = {.address = 0x800799B4, .count = 24},
                    .grades = {.address = 0x80079C24, .count = 23},
                    .winChances = {.address = 0x8007A58C, .count = 4},
                    .cameraPresets = {.address = 0x8007A390, .count = 9},
                    .arenaModels = {.address = 0x8007A304, .count = 3},
                    .arenaTextures = {.address = 0x8007A338, .count = 3},
                    .arenaCollisions = {.address = 0x8007A358, .count = 3},
                    .arenaModelCounts = {.address = 0x801347FC, .count = 2},
                    .arenaTextureCounts = {.address = 0x801347FE, .count = 2},
                    .bracketRowY = {.address = 0x8007A48C, .count = 8},
                    .bracketHopY = {.address = 0x8007A474, .count = 24},
                    .bracketPaths = {.address = 0x8007A598, .count = 8},
                    .spritePalettes = {.address = 0x8007A49C, .count = 112},
                    .projectileIcons = {.address = 0x8007A50C, .count = 112},
                    .projectilePalettes = {.address = 0x8007A57C, .count = 16}},
        .versus = {.opponentBaseStats = {},
                   .grades = {},
                   .winChances = {},
                   .cameraPresets = {.address = 0x8007063C, .count = 9},
                   .arenaModels = {.address = 0x800705B4, .count = 3},
                   .arenaTextures = {.address = 0x800705FC, .count = 3},
                   .arenaCollisions = {.address = 0x80070630, .count = 3},
                   .arenaModelCounts = {.address = 0x80134A5C, .count = 3},
                   .arenaTextureCounts = {.address = 0x80134A60, .count = 3},
                   .bracketRowY = {},
                   .bracketHopY = {},
                   .bracketPaths = {},
                   .spritePalettes = {},
                   .projectileIcons = {},
                   .projectilePalettes = {}},
        .training = {.animations = {.address = 0x8008F050, .count = 67},
                     .learnableMoves = {.address = 0x8008F14C, .count = 7},
                     .learnableMovesWidth = 8,
                     .learnWeights = {.address = 0x8008F184, .count = 8},
                     .learnWeightsWidth = 3,
                     .slotReels = {.address = 0x8008F1AC, .count = 3},
                     .slotReelWidth = 13,
                     .assistRolls = {.address = 0x8008F2CC, .count = 10},
                     .spots = {.address = 0x8008F28C, .count = 8}},
        .training2 = {.animations = {.address = 0x8008DA20, .count = 67},
                      .learnableMoves = {},
                      .learnableMovesWidth = 0,
                      .learnWeights = {},
                      .learnWeightsWidth = 0,
                      .slotReels = {.address = 0x8008DAA8, .count = 3},
                      .slotReelWidth = 13,
                      .assistRolls = {.address = 0x8008DBC8, .count = 10},
                      .spots = {.address = 0x8008DB88, .count = 8}},
        .battle = {.flattenedShotTypes = {.address = 0x8007383C, .count = 129}},
    },
};

} // namespace

std::optional<OverlayTablesLayout> findOverlayTablesLayout(std::string_view version) {
  for (const OverlayTablesLayout& layout : OverlayLayoutList) {
    if (layout.version == version) {
      return layout;
    }
  }
  return std::nullopt;
}

} // namespace dwe::formats::exe
