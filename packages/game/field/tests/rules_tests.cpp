#include <AssetId.hpp>
#include <FieldExtraToilets.hpp>
#include <FieldRules.hpp>
#include <FileSystem.hpp>
#include <ModelData.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "FieldTestErrors.hpp"

namespace {

constexpr std::string_view Rules = R"(player:
  model: digimon/species_g/model
  radius: 100
  walk_speed: 400
  run_speed: 1000
  turn_speed: 0
partner:
  model: digimon/species_a/model
  radius: 120
  walk_speed: 452.5
  run_speed: 870
  turn_speed: 12.5
  run_distance: 3.5
  walk_distance: 2.5
  spawn_distance: 200
  trail_length: 30
  sight_half_width: 200
  stuck_seconds: 1.5
  teleport_distance: 2000
  happy_gesture_from: 31
  unhappy_gesture_below: -30
  gesture_idle_plays: 5
input:
  dead_zone: 0.2
  arrive_distance: 25
transition:
  frame_seconds: 0.05
  fade_out_frames: 20
  fade_in_frames: 10
  shade_step: 7
  shade_max: 160
  shade_full: 128
  name_frame: 10
time_of_day:
  day_start: 6
  dusk_start: 16
  night_start: 20
  dusk_light: [1.0, 0.7, 0.7]
  night_light: [0.5, 0.5, 0.5]
)";

std::string replaced(std::string_view text, std::string_view from, std::string_view to) {
  std::string result{text};
  result.replace(result.find(from), from.size(), to);
  return result;
}

} // namespace

TEST_CASE("field rules read every tunable") {
  const auto rules = dwe::game::field::parseFieldRules(Rules);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  CHECK(rules->player.model == "digimon/species_g/model");
  CHECK(rules->player.runSpeed == doctest::Approx(1000.0F));
  CHECK(rules->player.turnSpeed == doctest::Approx(0.0F));
  CHECK(rules->partner.mover.walkSpeed == doctest::Approx(452.5F));
  CHECK(rules->partner.mover.turnSpeed == doctest::Approx(12.5F));
  CHECK(rules->partner.trailLength == 30);
  CHECK(rules->partner.stuckSeconds == doctest::Approx(1.5F));
  CHECK(rules->partner.happyGestureFrom == 31);
  CHECK(rules->partner.unhappyGestureBelow == -30);
  CHECK(rules->partner.gestureIdlePlays == 5);
  CHECK(rules->input.deadZone == doctest::Approx(0.2F));
  CHECK(rules->transition.frameSeconds == doctest::Approx(0.05F));
  CHECK(rules->transition.fadeInFrames == 10);
  CHECK(rules->transition.shadeFull == 128);
  CHECK(rules->transition.nameFrame == 10);
  CHECK(rules->timeOfDay.duskStart == 16);
  CHECK(rules->timeOfDay.duskLight.g == doctest::Approx(0.7F));
  CHECK(rules->timeOfDay.nightLight.r == doctest::Approx(0.5F));
}

TEST_CASE("broken field rules are refused") {
  CHECK_FALSE(
      dwe::game::field::parseFieldRules(replaced(Rules, "radius: 100", "radius: 0")).has_value());
  CHECK_FALSE(
      dwe::game::field::parseFieldRules(replaced(Rules, "run_speed: 1000", "run_speed: 300"))
          .has_value());
  CHECK_FALSE(
      dwe::game::field::parseFieldRules(replaced(Rules, "walk_distance: 2.5", "walk_distance: 4"))
          .has_value());
  CHECK_FALSE(dwe::game::field::parseFieldRules(
                  replaced(Rules, "gesture_idle_plays: 5", "gesture_idle_plays: 0"))
                  .has_value());
  CHECK_FALSE(dwe::game::field::parseFieldRules(
                  replaced(Rules, "happy_gesture_from: 31", "happy_gesture_from: -40"))
                  .has_value());
  CHECK_FALSE(dwe::game::field::parseFieldRules(replaced(Rules, "dead_zone: 0.2", "dead_zone: 1"))
                  .has_value());
  CHECK_FALSE(dwe::game::field::parseFieldRules(replaced(Rules, "turn_speed: 0", "turn_speed: -1"))
                  .has_value());
  CHECK_FALSE(dwe::game::field::parseFieldRules(replaced(Rules, "dusk_start: 16", "dusk_start: 21"))
                  .has_value());
  CHECK_FALSE(dwe::game::field::parseFieldRules(replaced(Rules, "shade_step: 7", "shade_step: 0"))
                  .has_value());
  CHECK_FALSE(dwe::game::field::parseFieldRules(replaced(Rules, "shade_max: 160", "shade_max: 300"))
                  .has_value());
  CHECK_FALSE(
      dwe::game::field::parseFieldRules(replaced(Rules, "frame_seconds: 0.05", "frame_seconds: 0"))
          .has_value());
  CHECK_FALSE(dwe::game::field::parseFieldRules(
                  replaced(Rules, "night_light: [0.5, 0.5, 0.5]", "night_light: [0.5, 2]"))
                  .has_value());
  const auto unknown = dwe::game::field::parseFieldRules(
      replaced(Rules, "  radius: 120", "  radius: 120\n  size: 2"));
  REQUIRE_FALSE(unknown.has_value());
  CHECK(unknown.error().message.find("'size'") != std::string::npos);
  const auto missing =
      dwe::game::field::parseFieldRules(replaced(Rules, "  trail_length: 30\n", ""));
  REQUIRE_FALSE(missing.has_value());
  CHECK(missing.error().message.find("trail_length") != std::string::npos);
}

TEST_CASE("the fade's shades follow the original's curve") {
  // fade.c: renderFadeOut and renderFadeIn with fadeToBlack(20) and fadeFromBlack(20): a step of
  // 160 / 21 = 7.
  const dwe::game::field::TransitionRules rules;
  using dwe::game::field::fadeInShade;
  using dwe::game::field::fadeOutShade;
  using dwe::game::field::shadeDarkness;
  // The fade in falls from 160 by 7 per frame and ends at 20 on its 20th frame.
  CHECK(fadeInShade(rules, 1) == 153);
  CHECK(fadeInShade(rules, 10) == 90);
  CHECK(fadeInShade(rules, 20) == 20);
  CHECK(fadeInShade(rules, 30) == 0);
  // The fade out starts from those 20: 27 on its first frame, 7 more per frame, at most 160.
  CHECK(fadeOutShade(rules, 1) == 27);
  CHECK(fadeOutShade(rules, 10) == 90);
  CHECK(fadeOutShade(rules, 19) == 153);
  CHECK(fadeOutShade(rules, 30) == 160);
  for (std::int32_t frame = 1; frame < rules.fadeOutFrames; ++frame) {
    CHECK(fadeOutShade(rules, frame + 1) - fadeOutShade(rules, frame) == 7);
  }
  // The subtracted grey is the white texel times shade / 128: black from 128 on (the fade out's
  // 16th frame).
  CHECK(shadeDarkness(rules, 0) == doctest::Approx(0.0F));
  CHECK(shadeDarkness(rules, 64) == doctest::Approx(0.5F));
  CHECK(shadeDarkness(rules, fadeOutShade(rules, 15)) < 1.0F);
  CHECK(shadeDarkness(rules, fadeOutShade(rules, 16)) == doctest::Approx(1.0F));
  CHECK(shadeDarkness(rules, 160) == doctest::Approx(1.0F));
}

TEST_CASE("field warps read the start, and the old scripted warps are refused") {
  const auto warps = dwe::game::field::parseFieldWarps("start:\n  map: twna01\n  exit: 1\n");
  REQUIRE_MESSAGE(warps.has_value(), errorOf(warps));
  CHECK(warps->startMap == "twna01");
  CHECK(warps->startExit == 1);
  // The scripts' warps moved to field/script_warps (docs/architecture/script-warps.md).
  CHECK_FALSE(dwe::game::field::parseFieldWarps("start:\n  map: a\n  exit: 0\nscripted_warps: []\n")
                  .has_value());
}

TEST_CASE("the game pack's field data is valid") {
  const dwe::assets::DiskFileSystem disk;
  // The game pack depends on base; a stand-in manifest lets it mount alone.
  dwe::assets::MemoryFileSystem memory;
  const auto files = dwe::assets::listPackFiles(disk, DWE_GAME_PACK);
  REQUIRE_MESSAGE(files.has_value(), errorOf(files));
  memory.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
  const auto manifest = disk.readFile(std::filesystem::path{DWE_GAME_PACK} / "pack.yaml");
  REQUIRE(manifest.has_value());
  memory.addFile("game/pack.yaml", *manifest);
  for (const auto& file : *files) {
    const auto bytes = disk.readFile(std::filesystem::path{DWE_GAME_PACK} / file.path);
    REQUIRE(bytes.has_value());
    memory.addFile("game/" + file.path, *bytes);
  }
  const std::vector<std::filesystem::path> packs{"base", "game"};
  const auto vfs = dwe::assets::VirtualFileSystem::mount(memory, packs);
  REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
  const auto rules = dwe::game::field::loadFieldRules(*vfs);
  CHECK_MESSAGE(rules.has_value(), errorOf(rules));
  // field/triggers keeps the original's bands (trigger_bands_tests.cpp checks them one by one).
  CHECK((rules && rules->triggers == dwe::game::field::TriggerBands{}));
  const auto warps = dwe::game::field::loadFieldWarps(*vfs);
  CHECK_MESSAGE(warps.has_value(), errorOf(warps));
  const auto toilets = dwe::game::field::loadExtraToilets(*vfs);
  CHECK_MESSAGE(toilets.has_value(), errorOf(toilets));
  REQUIRE((toilets && !toilets->empty()));
  // Every booth's model is in the packs and loads.
  for (const auto& toilet : *toilets) {
    std::vector<dwe::game::field::ToiletBooth> booths{toilet.booth};
    booths.insert(booths.end(), toilet.larger.begin(), toilet.larger.end());
    for (const auto& booth : booths) {
      const auto id = dwe::assets::AssetId::parse(booth.model);
      REQUIRE_MESSAGE(id.has_value(), booth.model);
      const auto model = dwe::assets::loadModel(*vfs, *id);
      CHECK_MESSAGE(model.has_value(), errorOf(model));
    }
  }
}

TEST_CASE("extra toilets read their booth's map, place, facing and model, and refuse a bad one") {
  using dwe::game::field::parseExtraToilets;
  const auto toilets = parseExtraToilets(
      "model: props/booth\n"
      "toilets:\n"
      "  - {map: room, position: [-800, -3400], facing: 0}\n"
      "  - {map: hall, position: [100, 200], facing: 1024, model: props/other}\n");
  REQUIRE_MESSAGE(toilets.has_value(), errorOf(toilets));
  REQUIRE(toilets->size() == 2);
  CHECK(toilets->at(0).map == "room");
  CHECK(toilets->at(0).position == glm::ivec2{-800, -3400});
  CHECK(toilets->at(0).booth.model == "props/booth");
  CHECK(toilets->at(1).booth.model == "props/other");
  // Rotation 0 faces -z on the original's axes, 1024 faces -x: the partner stops just outside the
  // booth's front that way, then walks to its middle.
  const auto first = toilets->at(0).points();
  CHECK(first.x1 == -800);
  CHECK(first.z1 == -3600);
  CHECK(first.x2 == -800);
  CHECK(first.z2 == -3400);
  const auto second = toilets->at(1).points();
  CHECK(second.x1 == -100);
  CHECK(second.z1 == 200);
  const std::string_view model = "model: props/booth\ntoilets:\n";
  const auto refused = [&model](std::string_view entry) {
    return !parseExtraToilets(std::string{model} + std::string{entry});
  };
  CHECK(refused("  - {map: room, position: [0, 0], facing: 4096}\n"));
  CHECK(refused("  - {map: room, position: [0, 0]}\n"));
  CHECK(refused("  - {map: room, position: [0], facing: 0}\n"));
  CHECK(refused("  - {map: room, position: [0, 0], facing: 0, x: 1}\n"));
  CHECK_FALSE(parseExtraToilets("toilets:\n  - {map: room, position: [0, 0], facing: 0}\n"));
}

TEST_CASE(
    "an extra toilet's bigger booths come after it, each bigger, and only for the shared model") {
  using dwe::game::field::parseExtraToilets;
  const std::string sizes = "model: props/booth\nsize: 260\nclear: 280\nlarger:\n"
                            "  - {model: props/tall, size: 320, clear: 345}\n";
  const std::string place = "map: room, position: [0, 0], facing: 0";
  const auto toilets =
      parseExtraToilets(sizes + "toilets:\n  - {" + place + ", largest: [60, 0]}\n  - {" + place +
                        ", model: props/other}\n");
  REQUIRE_MESSAGE(toilets.has_value(), errorOf(toilets));
  CHECK(toilets->at(0).booth.side == 260);
  REQUIRE(toilets->at(0).larger.size() == 1);
  CHECK(toilets->at(0).larger[0].model == "props/tall");
  CHECK(toilets->at(0).largestPosition == glm::ivec2{60, 0});
  CHECK(toilets->at(1).booth.side == dwe::game::field::ExtraToiletSide);
  CHECK(toilets->at(1).larger.empty());
  const auto refused = [](std::string_view larger) {
    return !parseExtraToilets("model: props/booth\nsize: 260\nlarger:\n  - " + std::string{larger} +
                              "\ntoilets: []\n");
  };
  CHECK(refused("{model: props/tall, size: 260, clear: 345}"));
  CHECK(refused("{model: props/tall, size: 1001, clear: 345}"));
  CHECK(refused("{model: props/tall, size: 320}"));
}

TEST_CASE("the toilet booth of the green gym is the smallest its partner fits in") {
  using dwe::game::field::PartnerRoom;
  const dwe::assets::DiskFileSystem disk;
  const auto bytes =
      disk.readFile(std::filesystem::path{DWE_GAME_PACK} / "field" / "extra_toilets.yaml");
  REQUIRE(bytes.has_value());
  const auto toilets = dwe::game::field::parseExtraToilets(
      std::string{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  REQUIRE_MESSAGE(toilets.has_value(), errorOf(toilets));
  const auto& booth = toilets->at(0);
  // The partners as the field draws them: the first frame of the clip they stand with.
  struct Partner {
    std::string_view name;
    PartnerRoom room;
    std::int32_t side;
  };
  const std::vector<Partner> partners{
      {.name = "Botamon, the smallest",
       .room = {.width = 144.0F, .height = 107.0F, .ahead = 71.0F, .behind = 67.0F},
       .side = 260},
      {.name = "Agumon",
       .room = {.width = 201.0F, .height = 253.0F, .ahead = 140.0F, .behind = 82.0F},
       .side = 260},
      {.name = "Gabumon",
       .room = {.width = 208.0F, .height = 311.0F, .ahead = 128.0F, .behind = 132.0F},
       .side = 320},
      {.name = "Angemon",
       .room = {.width = 345.0F, .height = 403.0F, .ahead = 73.0F, .behind = 155.0F},
       .side = 385},
      {.name = "Leomon",
       .room = {.width = 293.0F, .height = 446.0F, .ahead = 101.0F, .behind = 229.0F},
       .side = 450},
      {.name = "Greymon, too long for the largest",
       .room = {.width = 385.0F, .height = 449.0F, .ahead = 361.0F, .behind = 281.0F},
       .side = 450},
      {.name = "Machinedramon, the widest and the tallest",
       .room = {.width = 781.0F, .height = 650.0F, .ahead = 478.0F, .behind = 545.0F},
       .side = 450},
  };
  for (const Partner& partner : partners) {
    CAPTURE(partner.name);
    const auto fitted = booth.fitted(partner.room);
    CHECK(fitted.booth.side == partner.side);
    // The partner stands inside, and the point it comes from is outside.
    const float half = static_cast<float>(partner.side) / 2.0F;
    CHECK(fitted.standing >= 0.0F);
    CHECK(fitted.standing <= half);
    const auto points = fitted.points();
    CHECK(fitted.covers(points.secondPoint(0.0F), 1.0F));
    CHECK_FALSE(fitted.covers(points.firstPoint(0.0F), 0.0F));
    // Whatever the size, it reaches as far to the bush and to the fence: it grows away from both.
    const glm::vec3 ahead = dwe::assets::forwardOfYaw(fitted.yaw()) * half;
    const glm::vec3 across{ahead.z, 0.0F, -ahead.x};
    const glm::vec3 back = fitted.worldPosition() - ahead;
    CHECK((back - across).x == doctest::Approx(-941.0F).epsilon(0.001));
    CHECK((back + across).z == doctest::Approx(3259.0F).epsilon(0.001));
  }
  // The room of two partners holds both.
  const auto both = partners.front().room.with(partners.back().room);
  CHECK(both.height == std::max(partners.front().room.height, partners.back().room.height));
  CHECK(both.width == std::max(partners.front().room.width, partners.back().room.width));
}

TEST_CASE("an extra toilet's booth stands on 2 x 2 cells and its trigger strip is in front") {
  using dwe::assets::CollisionCell;
  // Original (1000, -1000) is world (1000, 0, 1000), the corner of cells 59 and 60; rotation 0
  // faces world +z (rows grow), 1024 world -x (columns shrink).
  dwe::game::field::ExtraToilet toilet{
      .map = "room", .position = {1000, -1000}, .facing = 0, .booth = {.model = "props/booth"}};
  const auto sorted = [](std::vector<CollisionCell> cells) {
    std::ranges::sort(cells, {},
                      [](CollisionCell cell) { return std::pair{cell.row, cell.column}; });
    return cells;
  };
  CHECK(sorted(toilet.footprint()) == std::vector<CollisionCell>{{.column = 59, .row = 59},
                                                                 {.column = 60, .row = 59},
                                                                 {.column = 59, .row = 60},
                                                                 {.column = 60, .row = 60}});
  CHECK(sorted(toilet.frontCells()) == std::vector<CollisionCell>{{.column = 59, .row = 61},
                                                                  {.column = 60, .row = 61},
                                                                  {.column = 59, .row = 62},
                                                                  {.column = 60, .row = 62}});
  toilet.facing = 1024;
  CHECK(sorted(toilet.frontCells()) == std::vector<CollisionCell>{{.column = 57, .row = 59},
                                                                  {.column = 58, .row = 59},
                                                                  {.column = 57, .row = 60},
                                                                  {.column = 58, .row = 60}});
  // Turned an eighth, it still stands on four cells and keeps a strip in front.
  toilet.facing = 512;
  CHECK(toilet.footprint().size() == 4);
  CHECK(toilet.frontCells().size() == 5);
}
