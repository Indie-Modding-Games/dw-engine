#include <AssetsPak.hpp>
#include <FileSystem.hpp>
#include <MapDocument.hpp>
#include <TestSupportUserAssets.hpp>
#include <UiMinimap.hpp>
#include <UiMinimapGround.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {
namespace {

// A grid from rows of characters: '#' blocked, '.' walkable, 'E' exit.
MinimapGrid gridOf(const std::vector<std::string_view>& rows) {
  MinimapGrid grid{
      .columns = static_cast<int>(rows.front().size()),
      .rows = static_cast<int>(rows.size()),
      .cells = {},
      .cellSize = 100.0F,
      .originX = -500.0F,
      .originZ = -300.0F,
  };
  for (const std::string_view row : rows) {
    for (const char cell : row) {
      MinimapCell kind = MinimapCell::Walkable;
      if (cell == '#') {
        kind = MinimapCell::Blocked;
      } else if (cell == 'E') {
        kind = MinimapCell::Exit;
      }
      grid.cells.push_back(kind);
    }
  }
  return grid;
}

std::uint32_t minimapPixelAt(const assets::Image& image, std::uint32_t x, std::uint32_t y) {
  const std::size_t offset = ((static_cast<std::size_t>(y) * image.width) + x) * 4;
  std::uint32_t rgba = 0;
  for (std::size_t channel = 0; channel < 4; ++channel) {
    rgba = (rgba << 8U) | static_cast<std::uint32_t>(image.pixels[offset + channel]);
  }
  return rgba;
}

} // namespace

TEST_CASE("a room stands still in the disc, whole and centred") {
  const std::optional<MinimapStage> made = minimapStageOf(gridOf({
      "##########",
      "##........",
      "##.......E",
      "##########",
  }));
  REQUIRE(made.has_value());
  const MinimapStage stage = made.value_or(MinimapStage{});
  CHECK(stage.still);
  // Columns 2 to 9 and rows 1 and 2: the middle is column 6, row 2, wherever the player is.
  CHECK(stage.centreX(-5000.0F) == doctest::Approx(100.0F));
  CHECK(stage.centreX(5000.0F) == doctest::Approx(100.0F));
  CHECK(stage.centreZ(0.0F) == doctest::Approx(-100.0F));
  // A small room is not blown up past the closest view.
  CHECK(stage.viewRadius == doctest::Approx(500.0F));
  // The painting has all the disc shows.
  CHECK(stage.layout.firstColumn == 1);
  CHECK(stage.layout.columns == 10);
  CHECK(stage.layout.firstRow == -3);
  CHECK(stage.layout.rows == 10);
}

TEST_CASE("a wide map follows the player and stops near the ground's edges") {
  const std::string open(60, '.');
  const std::vector<std::string_view> rows(12, open);
  const MinimapStage stage = minimapStageOf(gridOf(rows)).value_or(MinimapStage{});
  CHECK_FALSE(stage.still);
  CHECK(stage.viewRadius == doctest::Approx(1800.0F));
  // Along the long side it goes with the player; across the short one it stays in the middle.
  CHECK(stage.centreX(2000.0F) == doctest::Approx(2000.0F));
  CHECK(stage.centreX(-500.0F) == doctest::Approx(-500.0F + 1350.0F));
  CHECK(stage.centreZ(-300.0F) == doctest::Approx(300.0F));
  CHECK(stage.centreZ(900.0F) == doctest::Approx(300.0F));
}

TEST_CASE("a map without open ground has no stage") {
  CHECK_FALSE(minimapStageOf(gridOf({"###", "###"})).has_value());
  CHECK_FALSE(minimapStageOf(MinimapGrid{}).has_value());
}

TEST_CASE("scraps of open ground are left out unless a way out touches them") {
  std::vector<std::string> rows(20, std::string(40, '#'));
  for (std::size_t row = 1; row < 15; ++row) {
    rows[row].replace(1, 20, 20, '.');
  }
  rows[3][30] = '.'; // a cell nobody reaches
  rows[8][30] = '.'; // one with an exit beside it
  rows[8][31] = 'E';
  rows[18][38] = 'E'; // an exit away from any ground
  rows[10][5] = '#';  // a post
  for (std::size_t row = 4; row < 9; ++row) {
    rows[row].replace(12, 5, 5, '#'); // a house
  }
  const MinimapGrid ground =
      minimapGroundOf(gridOf(std::vector<std::string_view>{rows.begin(), rows.end()}));
  const auto at = [&](std::size_t column, std::size_t row) {
    return ground.cells[(row * 40U) + column];
  };
  CHECK(at(5, 5) == MinimapCell::Walkable);
  CHECK(at(30, 3) == MinimapCell::Blocked);
  CHECK(at(30, 8) == MinimapCell::Walkable);
  CHECK(at(31, 8) == MinimapCell::Exit);
  CHECK(at(38, 18) == MinimapCell::Blocked);
  CHECK(at(5, 10) == MinimapCell::Walkable);
  CHECK(at(14, 6) == MinimapCell::Blocked);
}

namespace {

// The alpha of a painting at a place of the grid, in cells.
std::uint32_t paintedAt(const assets::Image& image, const MinimapStage& stage, int pixels,
                        float column, float row) {
  const auto x = static_cast<std::uint32_t>(
      (column - static_cast<float>(stage.layout.firstColumn)) * static_cast<float>(pixels));
  const auto y = static_cast<std::uint32_t>((row - static_cast<float>(stage.layout.firstRow)) *
                                            static_cast<float>(pixels));
  return minimapPixelAt(image, x, y);
}

} // namespace

TEST_CASE("the ground is painted with a smooth outline and its ways out") {
  constexpr int Pixels = 8;
  const MinimapGrid grid = gridOf({
      "##########",
      "#......###",
      "#......###",
      "#.......EE",
      "#.......EE",
      "##########",
  });
  const MinimapStage stage = minimapStageOf(grid).value_or(MinimapStage{});
  const MinimapGroundStyle style{
      .floor = 0x204060FF, .edge = 0xFFFFFFFF, .exit = 0xFF8000FF, .picture = 0.0F};
  const assets::Image image = paintMinimapGround(grid, stage, style, Pixels);
  REQUIRE(image.width == static_cast<std::uint32_t>(stage.layout.columns * Pixels));
  CHECK(paintedAt(image, stage, Pixels, 3.5F, 2.5F) == 0x204060FF);
  CHECK(paintedAt(image, stage, Pixels, 9.0F, 4.0F) == 0xFF8000FF);
  CHECK((paintedAt(image, stage, Pixels, 0.2F, 2.5F) & 0xFFU) == 0);
  // The outline is on the wall's side of the ground, and cuts the corners.
  CHECK((paintedAt(image, stage, Pixels, 1.1F, 2.5F) >> 24U) > 0x80U);
  CHECK((paintedAt(image, stage, Pixels, 1.05F, 1.05F) & 0xFFU) < 0x80U);
}

TEST_CASE("the map's picture lies on the ground, and dimmed round it") {
  constexpr int Pixels = 4;
  MinimapGrid grid = gridOf({
      "########",
      "#......#",
      "#......#",
      "########",
  });
  // Two texels, red on the left half of the grid and green on the right one.
  grid.picture.image = {.width = 2,
                        .height = 1,
                        .pixels = {std::byte{0xFF}, std::byte{0}, std::byte{0}, std::byte{0xFF},
                                   std::byte{0}, std::byte{0xFF}, std::byte{0}, std::byte{0xFF}}};
  grid.picture.fromGrid = {1.0F / 8.0F, 0.0F, 0.0F, 0.0F, 1.0F / 4.0F, 0.0F, 0.0F, 0.0F, 1.0F};
  const MinimapStage stage = minimapStageOf(grid).value_or(MinimapStage{});
  const MinimapGroundStyle style{
      .floor = 0x000000FF, .edge = 0, .picture = 1.0F, .around = 1.0F, .gain = 1.0F, .dim = 0.5F};
  const assets::Image image = paintMinimapGround(grid, stage, style, Pixels);
  CHECK(paintedAt(image, stage, Pixels, 1.8F, 2.0F) == 0xFF0000FF);
  CHECK(paintedAt(image, stage, Pixels, 6.2F, 2.0F) == 0x00FF00FF);
  CHECK((paintedAt(image, stage, Pixels, 0.3F, 0.3F) >> 24U) == 0x80U);
  // Past the picture there is nothing.
  CHECK(paintedAt(image, stage, Pixels, 4.0F, -1.0F) == 0);
}

TEST_CASE("a painting nobody waits for any more gives up") {
  std::stop_source stop;
  stop.request_stop();
  const MinimapGrid grid = gridOf({"....", "...."});
  const MinimapStage stage = minimapStageOf(grid).value_or(MinimapStage{});
  CHECK(paintMinimapGround(grid, stage, {}, 4, stop.get_token()).width == 0);
}

TEST_CASE("world positions land on the minimap image") {
  const MinimapLayout layout{.firstColumn = 1,
                             .firstRow = 1,
                             .columns = 3,
                             .rows = 2,
                             .pixelsPerCell = 2,
                             .cellSize = 100.0F,
                             .originX = -500.0F,
                             .originZ = -300.0F};
  // Columns 1-3 and rows 1-2: x from -400 to -100, z from -200 to 0.
  const MinimapPoint corner = locateOnMinimap(layout, -400.0F, -200.0F);
  CHECK(corner.u == doctest::Approx(0.0F));
  CHECK(corner.v == doctest::Approx(0.0F));
  const MinimapPoint center = locateOnMinimap(layout, -250.0F, -100.0F);
  CHECK(center.u == doctest::Approx(0.5F));
  CHECK(center.v == doctest::Approx(0.5F));
  const MinimapPoint outside = locateOnMinimap(layout, 1000.0F, -1000.0F);
  CHECK(outside.u > 1.0F);
  CHECK(outside.v < 0.0F);
}

TEST_CASE("markers turn with the facing direction, clockwise from up (-Z)") {
  CHECK(minimapHeading(0.0F, -1.0F) == doctest::Approx(0.0F));
  CHECK(minimapHeading(1.0F, 0.0F) == doctest::Approx(90.0F));
  CHECK(minimapHeading(0.0F, 1.0F) == doctest::Approx(180.0F));
  CHECK(minimapHeading(-1.0F, 0.0F) == doctest::Approx(-90.0F));
}

TEST_CASE("the round minimap's window is centred on the player, north-up") {
  const MinimapLayout layout{.firstColumn = 2,
                             .firstRow = 1,
                             .columns = 20,
                             .rows = 10,
                             .pixelsPerCell = 6,
                             .cellSize = 100.0F,
                             .originX = -1000.0F,
                             .originZ = -500.0F};
  // The player at column 7, row 4 of the image: the window's centre is there, and its radius is
  // the view's 400 units (4 cells) over the image's 20 columns and 10 rows.
  const MinimapDiscView view = minimapDiscView(layout, -1000.0F + 900.0F, -500.0F + 500.0F, 400.0F);
  CHECK(view.centre.u == doctest::Approx(7.0F / 20.0F));
  CHECK(view.centre.v == doctest::Approx(4.0F / 10.0F));
  CHECK(view.radiusU == doctest::Approx(4.0F / 20.0F));
  CHECK(view.radiusV == doctest::Approx(4.0F / 10.0F));
  // An empty layout gives the whole image.
  const MinimapDiscView none = minimapDiscView(MinimapLayout{}, 0.0F, 0.0F, 400.0F);
  CHECK(none.centre.u == doctest::Approx(0.5F));
  CHECK(none.radiusV == doctest::Approx(0.5F));
}

TEST_CASE("a marker lands on the disc from the player, and out of view it waits on the rim") {
  // East is right and south (+Z) is down, in parts of the radius.
  const MinimapDiscPoint east = locateOnDisc(100.0F, 200.0F, 1000.0F, 600.0F, 200.0F, 0.9F);
  CHECK(east.x == doctest::Approx(0.5F));
  CHECK(east.y == doctest::Approx(0.0F));
  CHECK_FALSE(east.pinned);
  const MinimapDiscPoint south = locateOnDisc(100.0F, 200.0F, 1000.0F, 100.0F, 500.0F, 0.9F);
  CHECK(south.x == doctest::Approx(0.0F));
  CHECK(south.y == doctest::Approx(0.3F));
  // Far to the north-west: pinned at 0.9 of the radius, in the same direction.
  const MinimapDiscPoint far = locateOnDisc(0.0F, 0.0F, 1000.0F, -3000.0F, -3000.0F, 0.9F);
  CHECK(far.pinned);
  CHECK(far.x == doctest::Approx(-0.9F / std::numbers::sqrt2_v<float>));
  CHECK(far.y == doctest::Approx(-0.9F / std::numbers::sqrt2_v<float>));
  CHECK(std::hypot(far.x, far.y) == doctest::Approx(0.9F));
}

TEST_CASE("the marks are white shapes with a dark outline, each its own") {
  constexpr std::array Shapes{MinimapShape::Player, MinimapShape::Partner, MinimapShape::Enemy,
                              MinimapShape::Item,   MinimapShape::Talker,  MinimapShape::Shop,
                              MinimapShape::Door,   MinimapShape::North,   MinimapShape::Sun,
                              MinimapShape::Moon};
  std::vector<assets::Image> made;
  for (const MinimapShape shape : Shapes) {
    CAPTURE(static_cast<int>(shape));
    const assets::Image mark = buildMinimapMark(shape, 64);
    REQUIRE(mark.width == 64);
    REQUIRE(mark.height == 64);
    CHECK(minimapPixelAt(mark, 0, 0) == 0);
    std::size_t white = 0;
    std::size_t dark = 0;
    for (std::uint32_t y = 0; y < mark.height; ++y) {
      for (std::uint32_t x = 0; x < mark.width; ++x) {
        const std::uint32_t pixel = minimapPixelAt(mark, x, y);
        white += pixel == 0xFFFFFFFFU ? 1U : 0U;
        dark += (pixel & 0xFFU) == 0xFFU && (pixel >> 24U) < 0x20U ? 1U : 0U;
      }
    }
    CHECK(white > 200);
    CHECK(dark > 100);
    for (const assets::Image& other : made) {
      CHECK(other.pixels != mark.pixels);
    }
    made.push_back(mark);
  }
}

TEST_CASE("a map's collision becomes a minimap grid") {
  assets::MapDocument map;
  const auto cellAt = [](int column, int row) {
    return assets::CollisionCell{.column = column, .row = row};
  };
  map.collision.setValue(cellAt(3, 4), assets::MapCollision::BlockedBit);
  map.collision.setValue(cellAt(5, 4), 110); // warp 0 leads to a map
  map.collision.setValue(cellAt(6, 4), 111); // warp 1 leads nowhere
  map.collision.setValue(cellAt(7, 4), 112); // warp 2 is not in the document
  map.collision.setValue(cellAt(8, 4), 60);  // a step trigger
  map.warps.push_back(assets::MapWarp{.exit = 0, .targetMap = 3, .targetMapId = "twna02"});
  map.warps.push_back(assets::MapWarp{.exit = 1, .targetMap = 900, .targetMapId = std::nullopt});

  const MinimapGrid grid = minimapGridOf(map);
  REQUIRE(grid.columns == 100);
  REQUIRE(grid.rows == 100);
  REQUIRE(grid.cells.size() == 10000);
  const auto at = [&](int column, int row) {
    return grid.cells[(static_cast<std::size_t>(row) * 100U) + static_cast<std::size_t>(column)];
  };
  CHECK(at(0, 0) == MinimapCell::Walkable);
  CHECK(at(3, 4) == MinimapCell::Blocked);
  CHECK(at(5, 4) == MinimapCell::Exit);
  CHECK(at(6, 4) == MinimapCell::Walkable);
  CHECK(at(7, 4) == MinimapCell::Walkable);
  CHECK(at(8, 4) == MinimapCell::Walkable);
  // Cell (50, 50) starts at the world origin.
  CHECK(grid.originX == doctest::Approx(-5000.0F));
  CHECK(grid.originZ == doctest::Approx(-5000.0F));
  CHECK(grid.cellSize == doctest::Approx(100.0F));

  // A step cell whose script changes the map (gias00's south edge, section 51) is an exit too.
  constexpr std::array<std::int32_t, 1> StepExits{60};
  const MinimapGrid withSteps = minimapGridOf(map, StepExits);
  const std::size_t stepCell = (4U * 100U) + 8U;
  CHECK(withSteps.cells[stepCell] == MinimapCell::Exit);
  CHECK(withSteps.cells[(4U * 100U) + 6U] == MinimapCell::Walkable);
}

TEST_CASE("the user's disc, extracted: every map with a file gives a minimap") {
  const std::optional<std::filesystem::path> mountedContent = dwe::test_support::userContent();
  if (!mountedContent) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  const std::filesystem::path& content = *mountedContent;
  const assets::DiskFileSystem disk;
  const auto packs = assets::findPacks(disk, content);
  REQUIRE(packs.has_value());
  const auto opened = assets::openPacks(disk, packs->packs, dwe::assets::PackOrigin::Engine);
  REQUIRE(opened.has_value());
  const auto vfs = assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE(vfs.has_value());
  const auto map = assets::loadMapDocument(*vfs, "twna01");
  REQUIRE(map.has_value());
  const MinimapGrid ground = minimapGroundOf(minimapGridOf(*map));
  const std::optional<MinimapStage> stage = minimapStageOf(ground);
  REQUIRE(stage.has_value());
  const assets::Image image = paintMinimapGround(ground, *stage, {}, 4);
  MESSAGE("twna01: " << image.width << " x " << image.height);
  CHECK(image.width > 60);
  CHECK(image.height > 60);
  // Warps of twna01 lead to other maps, so the minimap shows exits.
  int exits = 0;
  for (const MinimapCell cell : minimapGridOf(*map).cells) {
    exits += cell == MinimapCell::Exit ? 1 : 0;
  }
  CHECK(exits > 0);
}

} // namespace dwe::ui
