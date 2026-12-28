#include <CoreYaml.hpp>
#include <MapDocument.hpp>
#include <UiMinimap.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "MinimapMarks.hpp"
#include "MinimapPicture.hpp"
#include "minimap_enemies.hpp"

namespace dwe::app {
namespace {

constexpr std::uint8_t North = 112;
constexpr std::uint8_t Shut = 113;
constexpr std::uint8_t South = 51;

// A row of cells of one trigger.
void lay(assets::MapCollision& collision, assets::CollisionCell cell, int count,
         std::uint8_t value) {
  for (; count > 0; --count, ++cell.column) {
    collision.setValue(cell, value);
  }
}

// Two ways north with one trigger, one shut and one south to a place never visited.
std::vector<MinimapDoor> townDoors() {
  assets::MapCollision collision;
  lay(collision, {.column = 40, .row = 40}, 3, North);
  lay(collision, {.column = 40, .row = 41}, 3, North);
  lay(collision, {.column = 60, .row = 40}, 1, North);
  lay(collision, {.column = 50, .row = 50}, 2, Shut);
  lay(collision, {.column = 50, .row = 60}, 3, South);
  return minimapDoors(
      collision,
      [](std::int32_t trigger) -> std::optional<std::string> {
        if (trigger == Shut) {
          return std::nullopt;
        }
        return trigger == North ? "forest" : "cave";
      },
      [](std::string_view map) { return map == "forest"; });
}

} // namespace

TEST_CASE("the minimap has one door for each way out that is open now") {
  const std::vector<MinimapDoor> doors = townDoors();
  REQUIRE(doors.size() == 3);
  CHECK(doors[0].target == "forest");
  CHECK(doors[0].visited);
  // Columns 40 to 42 are x -1000 to -700; the door is on one of its cells.
  CHECK(doors[0].from.x == doctest::Approx(-1000.0F));
  CHECK(doors[0].to.x == doctest::Approx(-700.0F));
  CHECK(doors[0].at.x == doctest::Approx(-850.0F));
  CHECK(doors[1].at.x == doctest::Approx(1050.0F));
  CHECK(doors[2].target == "cave");
  CHECK_FALSE(doors[2].visited);
}

TEST_CASE("only a door the player has used waits on the rim or says where it leads") {
  const std::vector<MinimapDoor> doors = townDoors();
  const std::vector<ui::MinimapMark> marks = doorMarks(doors);
  REQUIRE(marks.size() == 3);
  CHECK(marks[0].kind == ui::MinimapMarkKind::Door);
  CHECK(marks[0].pinned);
  CHECK_FALSE(marks[2].pinned);

  // Beside the door north, far from it, and beside the one to a place never visited.
  const MinimapDoor* near = doorNear(doors, {-850.0F, -600.0F});
  REQUIRE(near != nullptr);
  CHECK(near->target == "forest");
  CHECK(doorNear(doors, {-850.0F, -300.0F}) == nullptr);
  CHECK(doorNear(doors, {150.0F, 1050.0F}) == nullptr);
}

TEST_CASE("the minimap marks who the player has met, by what talking to them does") {
  const MapSections sections{.fighting = {3}, .wild = {}, .talking = {1, 2, 3}, .selling = {2}};
  std::vector<MinimapPerson> people{
      {.slot = 0, .scriptId = 1, .at = {100.0F, 0.0F}, .inWindow = true},
      {.slot = 1, .scriptId = 2, .at = {200.0F, 0.0F}, .inWindow = true},
      {.slot = 2, .scriptId = 3, .at = {300.0F, 0.0F}, .inWindow = true},
      {.slot = 3, .scriptId = 4, .at = {300.0F, 0.0F}, .inWindow = true},
      {.slot = 4, .scriptId = 1, .at = {400.0F, 0.0F}, .inWindow = false},
      {.slot = 5, .scriptId = 1, .at = {4000.0F, 0.0F}, .inWindow = true}};
  MinimapPeople met;
  CHECK(met.marks(people, sections).empty());
  met.meet(people, {0.0F, 0.0F});
  std::vector<ui::MinimapMark> marks = met.marks(people, sections);
  // The one who fights is an enemy, the fourth has nothing to say, and nobody saw the last two.
  REQUIRE(marks.size() == 2);
  CHECK(marks[0].kind == ui::MinimapMarkKind::Talker);
  CHECK(marks[1].kind == ui::MinimapMarkKind::Shop);
  CHECK(marks[1].x == doctest::Approx(200.0F));

  // Somebody met stays marked where they are, also behind the scenery.
  people[0].inWindow = false;
  people[0].at = {0.0F, 900.0F};
  marks = met.marks(people, sections);
  REQUIRE(marks.size() == 2);
  CHECK(marks[0].z == doctest::Approx(900.0F));
  met.enterMap();
  CHECK(met.marks(people, sections).empty());
}

TEST_CASE("a script's sections that talk and that sell are found along their jumps") {
  const auto listing = core::parseYaml(R"yaml(
code_start: 0x002c
sections:
- id: 0x0001
  at: l_0010
- id: 0x0002
  at: l_0020
- id: 0x0003
  at: l_0030
instructions:
- at: 0x0010
  label: l_0010
  op: show_textbox
  text: "Hello"
- at: 0x0012
  op: end_section
- at: 0x0020
  label: l_0020
  op: jump_to
  target: l_0010
- at: 0x0030
  label: l_0030
  op: call_routine
  routine: 1
- at: 0x0034
  op: end_section
)yaml");
  REQUIRE(listing.has_value());
  CHECK(talkingSections(*listing) == std::set<std::int32_t>{1, 2});
  CHECK(sellingSections(*listing) == std::set<std::int32_t>{3});
}

TEST_CASE("the ground keeps its own colour where the camera looks along it") {
  const assets::Image picture{.width = 1, .height = 1, .pixels = std::vector<std::byte>(4)};
  assets::MapDocument map;
  map.tiles.width = 3;
  map.tiles.height = 2;
  map.camera = {.viewpoint = {0, -152, -3834}, .reference = {0, 0, 0}, .projection = 1545};
  CHECK(minimapPictureOf(picture, map, {}).empty());

  map.camera.viewpoint = {0, -1300, -3834};
  CHECK_FALSE(minimapPictureOf(picture, map, {}).empty());
}

} // namespace dwe::app
