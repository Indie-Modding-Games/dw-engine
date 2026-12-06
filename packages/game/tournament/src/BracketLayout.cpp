#include <BracketLayout.hpp>
#include <TournamentYaml.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <string_view>
#include <utility>

namespace dwe::game::tournament {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view StadiumText = "data/stadium";
constexpr std::string_view BracketKey = "bracket";
constexpr std::string_view RowYKey = "row_y";
constexpr std::string_view HopYKey = "hop_y";
constexpr std::string_view PathsKey = "paths";
constexpr std::string_view PathXKey = "x";
constexpr std::string_view PathFlipKey = "flip";
constexpr std::string_view SpritePalettesKey = "sprite_palettes";
constexpr std::string_view ProjectileIconsKey = "projectile_icons";
constexpr std::string_view ProjectilePalettesKey = "projectile_palettes";
constexpr std::size_t Steps = 8;
// STD_renderBracketDigimon: 16 x 16 cells, a species' four in a 32 x 32 block, 64 species a page;
// the page's last row and column are 15 wide.
constexpr std::int32_t Cell = 16;
constexpr std::int32_t Block = 32;
constexpr std::int32_t BlocksPerRow = 8;
constexpr std::int32_t SpeciesPerPage = 64;
constexpr std::int32_t PageSide = 256;
constexpr std::int32_t ShotCell = 8;
constexpr std::int32_t ShotRow = 0xC0;

std::int32_t at(const std::vector<std::int32_t>& values, std::int32_t index) {
  return index >= 0 && std::cmp_less(index, values.size()) ? values[static_cast<std::size_t>(index)]
                                                           : 0;
}

// The original keeps u and v in a byte.
std::int32_t wrap(std::int32_t value) {
  return ((value % PageSide) + PageSide) % PageSide;
}

} // namespace

core::Result<std::optional<BracketLayout>> parseBracketLayout(const core::YamlNode& stadium) {
  const YamlNode* node = stadium.find(BracketKey);
  if (node == nullptr) {
    return std::optional<BracketLayout>{};
  }
  YamlReader reader;
  BracketLayout layout;
  layout.rowY = readIntegers(reader, reader.field(*node, RowYKey), RowYKey);
  layout.hopY = readIntegers(reader, reader.field(*node, HopYKey), HopYKey);
  const auto paths = reader.sequence(reader.field(*node, PathsKey), PathsKey, Entrants);
  for (std::size_t slot = 0; slot < paths.size() && slot < Entrants; ++slot) {
    const auto xs = reader.sequence(reader.field(paths[slot], PathXKey), PathXKey, Steps);
    const auto flips = reader.sequence(reader.field(paths[slot], PathFlipKey), PathFlipKey, Steps);
    for (std::size_t step = 0; step < Steps && step < xs.size() && step < flips.size(); ++step) {
      layout.paths.at(slot).x.at(step) = reader.integer<std::int32_t>(xs[step]);
      layout.paths.at(slot).flip.at(step) = reader.integer<std::int32_t>(flips[step]) != 0;
    }
  }
  layout.spritePalettes =
      readIntegers(reader, reader.field(*node, SpritePalettesKey), SpritePalettesKey);
  layout.projectileIcons =
      readIntegers(reader, reader.field(*node, ProjectileIconsKey), ProjectileIconsKey);
  layout.projectilePalettes =
      readIntegers(reader, reader.field(*node, ProjectilePalettesKey), ProjectilePalettesKey);
  if (reader.ok() && (layout.rowY.size() < Steps || layout.hopY.empty())) {
    reader.fail(*node, "the bracket has too few rows");
  }
  if (!reader.ok()) {
    return std::unexpected{reader.error(StadiumText)};
  }
  return std::optional<BracketLayout>{std::move(layout)};
}

BracketCell bracketSpriteCell(const BracketLayout& layout, std::int32_t species,
                              std::int32_t face) {
  // u = ((tile - 1) % 32) * 32 and v = ((tile - 1) / 8) * 32, both bytes; the page is tile / 64.
  const std::int32_t index = species - 1;
  BracketCell cell{.page = species / SpeciesPerPage,
                   .u = wrap(((index % (BlocksPerRow * 4)) * Block) + ((face & 1) * Cell)),
                   .v = wrap(((index / BlocksPerRow) * Block) + ((face / 2) * Cell)),
                   .width = Cell,
                   .height = Cell,
                   .palette = at(layout.spritePalettes, species)};
  if (cell.u == PageSide - Cell) {
    cell.width = Cell - 1;
  }
  if (cell.v == PageSide - Cell) {
    cell.height = Cell - 1;
  }
  return cell;
}

BracketCell bracketShotCell(const BracketLayout& layout, std::int32_t species) {
  const std::int32_t icon = at(layout.projectileIcons, species);
  return {.page = 1,
          .u = wrap((icon * ShotCell) - ShotCell),
          .v = ShotRow,
          .width = ShotCell,
          .height = ShotCell,
          .palette = at(layout.projectilePalettes, icon - 1)};
}

} // namespace dwe::game::tournament
