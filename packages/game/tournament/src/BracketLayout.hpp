#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <Tournament.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::tournament {

// data/stadium's bracket (std_main.c: STD_BRACKET_ROW_Y, STD_BRACKET_HOP_Y, STD_BRACKET_PATHS,
// STD_DIGIMON_SPRITE_CLUT, STD_BRACKET_PROJECTILE_ICONS, STD_BRACKET_PROJECTILE_CLUTS).
struct BracketLayout {
  // The y of each step up the tree (8) and the loser's hop down, frame by frame.
  std::vector<std::int32_t> rowY;
  std::vector<std::int32_t> hopY;
  // By slot: the x of each step and whether the sprite faces right there.
  struct Path {
    std::array<std::int32_t, 8> x{};
    std::array<bool, 8> flip{};
  };
  std::array<Path, Entrants> paths{};
  // By species: the palette of its sprite and its shot's icon (1 = the first); by icon - 1, the
  // shot's palette.
  std::vector<std::int32_t> spritePalettes;
  std::vector<std::int32_t> projectileIcons;
  std::vector<std::int32_t> projectilePalettes;
};

// data/stadium's `bracket`; none in an extraction made before dwx read it.
core::Result<std::optional<BracketLayout>> parseBracketLayout(const core::YamlNode& stadium);

// A species' sprite cell in the bracket's sprite pages (STD_renderBracketDigimon): the page
// (stdtim 000 or 001), the top left corner of the 16 x 16 cell of `face` and its palette.
struct BracketCell {
  std::int32_t page = 0;
  std::int32_t u = 0;
  std::int32_t v = 0;
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::int32_t palette = 0;
};
[[nodiscard]] BracketCell bracketSpriteCell(const BracketLayout& layout, std::int32_t species,
                                            std::int32_t face);
// A species' shot (STD_renderBracketProjectile): an 8 x 8 cell of the second page.
[[nodiscard]] BracketCell bracketShotCell(const BracketLayout& layout, std::int32_t species);

} // namespace dwe::game::tournament
