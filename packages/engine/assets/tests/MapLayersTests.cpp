#include <AssetsContentCheck.hpp>
#include <FileSystem.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <MapLayers.hpp>
#include <MapTie.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "LayeredMap.hpp"
#include "map_documents.hpp"

using dwe::assets::AssetId;
using dwe::assets::loadMapLayers;
using dwe::assets::MapArt;
using dwe::assets::MapImages;
using dwe::assets::mapOfLayers;
using dwe::assets::MapPieceMove;
using dwe::assets::MapPointKind;
using dwe::assets::MapTie;
using dwe::assets::MapWaterKind;
using dwe::assets::MemoryFileSystem;
using dwe::assets::parseMapLayers;
using dwe::assets::testing::LayeredMap;
using dwe::assets::testing::OnlyDay;

namespace {

constexpr std::string_view Everything = R"(hours:
  day: {picture: day}
  dusk: {picture: dusk}
  night: {relight: night, top: 1.5}
cover: {picture: cover, near: 1500, far: 5200}
lights:
- {id: lamps, picture: lamps, strength: {day: 1, night: 1.5}, flicker: 0.05, speed: 0.7}
- {id: gate, picture: gate, on: false, trigger: 812}
pieces:
- {picture: {day: sheet, night: sheet_night}, box: [120, 30, 64, 80], from: [0, 8], depth: 2210,
   move: swing, pivot: [152, 32], amount: 2.5, speed: 0.4, phase: 0.2}
- {picture: sheet, box: [10, 20, 9, 6], foot: [14, 26], move: bob, amount: 3, shy: 30}
- {picture: wheel, box: [0, 0, 16, 16], from: [0, 0], depth: 900, move: turn, frames: 10, columns: 4, faces: vane,
   trigger: 813}
- {picture: bats, box: [40, 60, 24, 16], from: [0, 0], depth: 600, move: turn, frames: 8, speed: 0.2, amount: [90, -30],
   rest: [6, 20], roam: [50, 30], hours: [dusk, night], glow: true}
far:
- {picture: sky, factor: 0.1, drift: [2, 0], repeat: true, horizon: 160}
front:
- {picture: mist, factor: 1.2, scale: 1, offset: [0, 40], opacity: {day: 0.5, night: 1}, breathe: 0.25}
points:
- {kind: fireflies, box: [1, 2, 50, 30], count: 24, hours: [night]}
water: {shore: shore, kind: river, level: -0.5, along: 30, seed: 7, flow: [2, -1], glint: [9, 8],
        stands: [[10, 20, 0.5]], calm: [[1, 2, 3, 4]]}
)";

std::string failureOf(std::string_view yaml) {
  const auto layers = parseMapLayers(yaml);
  REQUIRE_FALSE(layers.has_value());
  return layers.error().message;
}

std::string manyPieces(int count, std::string_view move) {
  std::string pieces = "pieces:\n";
  for (int i = 0; i < count; ++i) {
    pieces += std::format("- {{picture: a, box: [0, 0, 4, 4], depth: 9, move: {}}}\n", move);
  }
  return pieces;
}

bool says(const std::string& message, std::string_view part) {
  INFO(message);
  return message.contains(part);
}

} // namespace

TEST_CASE("a layers.yaml says every layer of a map") {
  const auto layers = parseMapLayers(Everything);
  REQUIRE_MESSAGE(layers.has_value(), (layers ? "" : layers.error().message));
  CHECK(layers->hours[0]->picture == "day");
  CHECK(layers->hours[1]->picture == "dusk");
  CHECK(layers->hours[2]->relight == "night");
  CHECK(layers->hours[2]->top == 1.5F);
  CHECK(layers->cover->far == 5200.0F);
  REQUIRE(layers->lights.size() == 2);
  CHECK(layers->lights[0].strength == std::array{1.0F, 1.0F, 1.5F});
  CHECK(layers->lights[1].strength == std::array{1.0F, 1.0F, 1.0F});
  CHECK_FALSE(layers->lights[1].on);
  CHECK(layers->lights[1].trigger == 812);
  REQUIRE(layers->pieces.size() == 4);
  CHECK(layers->pieces[0].move == MapPieceMove::Swing);
  CHECK(layers->pieces[0].picture[2] == "sheet_night");
  CHECK(layers->pieces[0].from == glm::vec2{0.0F, 8.0F});
  CHECK(layers->pieces[1].amount == glm::vec2{0.0F, 3.0F});
  CHECK(layers->pieces[1].foot == glm::vec2{14.0F, 26.0F});
  CHECK(layers->pieces[2].frames == 10);
  CHECK(layers->pieces[2].columns == 4);
  CHECK(layers->pieces[2].faces == "vane");
  CHECK(layers->pieces[2].trigger == 813);
  CHECK(layers->pieces[1].shy == 30.0F);
  CHECK(layers->pieces[1].hours == dwe::assets::PerHour<bool>{true, true, true});
  CHECK(layers->pieces[3].amount == glm::vec2{90.0F, -30.0F});
  CHECK(layers->pieces[3].glow);
  CHECK_FALSE(layers->pieces[1].glow);
  CHECK(layers->pieces[3].rest == glm::vec2{6.0F, 20.0F});
  CHECK(layers->pieces[3].roam == glm::vec2{50.0F, 30.0F});
  CHECK(layers->pieces[3].hours == dwe::assets::PerHour<bool>{false, true, true});
  REQUIRE(layers->far.size() == 1);
  CHECK(layers->far[0].horizon == 160.0F);
  CHECK(layers->far[0].repeat);
  CHECK_FALSE(layers->far[0].scale.has_value());
  REQUIRE(layers->front.size() == 1);
  CHECK(layers->front[0].opacity == std::array{0.5F, 0.5F, 1.0F});
  REQUIRE(layers->points.size() == 1);
  CHECK(layers->points[0].kind == MapPointKind::Fireflies);
  CHECK(layers->points[0].hours == std::array{false, false, true});
}

TEST_CASE("the water of a layers.yaml says its shore and what stands in it") {
  const auto layers = parseMapLayers(Everything);
  REQUIRE(layers.has_value());
  REQUIRE(layers->water.has_value());
  CHECK(layers->water->shore == "shore");
  CHECK(layers->water->kind == MapWaterKind::River);
  CHECK(layers->water->level == -0.5F);
  CHECK(layers->water->along == 30.0F);
  CHECK(layers->water->seed == 7);
  CHECK(layers->water->flow == glm::vec2{2.0F, -1.0F});
  CHECK(layers->water->glint == glm::vec2{9.0F, 8.0F});
  REQUIRE(layers->water->stands.size() == 1);
  CHECK(layers->water->stands[0].radius == 0.5F);
  REQUIRE(layers->water->calm.size() == 1);
  CHECK(layers->water->calm[0].last == glm::vec2{3.0F, 4.0F});
}

TEST_CASE("a layers.yaml with a mistake says which one") {
  const auto with = [](std::string_view more) { return std::string{OnlyDay} + std::string{more}; };
  CHECK(says(failureOf("hours: {night: {picture: a}}\n"), "day"));
  CHECK(says(failureOf(with("keeps: [0]\n")), "a cover"));
  CHECK(says(failureOf("hours: {day: {picture: Day.webp}}\n"), "is not the name of a picture"));
  CHECK(says(failureOf("hours: {day: {picture: a}, night: {relight: b, top: 9}}\n"),
             "top is 9, not from 1 to 6"));
  CHECK(says(failureOf(with("cover: {picture: c, near: 900, far: 200}\n")), "under far"));
  CHECK(says(failureOf(with("lights: [{id: a, picture: b}, {id: a, picture: c}]\n")), "twice"));
  CHECK(says(failureOf(with("pieces: [{picture: a, box: [0, 0, 4, 4]}]\n")), "a depth or a foot"));
  CHECK(says(failureOf(with("pieces: [{picture: a, box: [0, 0, 4, 4], depth: 9, move: sway}]\n")),
             "needs a pivot"));
  CHECK(says(failureOf(with("pieces: [{picture: a, box: [0, 0, 4, 4], depth: 9, move: turn}]\n")),
             "frames"));
  CHECK(says(failureOf(with("pieces: [{picture: a, box: [0, 0, 4, 4], depth: 9, move: turn, "
                            "frames: 4, columns: 5}]\n")),
             "columns is 5"));
  CHECK(says(failureOf(with("pieces: [{picture: a, box: [0, 0, 4, 4], depth: 9, scale: 7}]\n")),
             "scale is 7, not from 0.25 to 6"));
  CHECK(says(failureOf(with(
                 "pieces: [{picture: a, box: [0, 0, 4, 4], depth: 9, move: bob, faces: vane}]\n")),
             "goes with move: turn"));
  CHECK(says(failureOf(with("far: [{picture: a, drift: [1, 0], horizon: 9}]\n")), "sideways"));
  CHECK(says(failureOf(with("far: [{picture: a, drift: [1, 1], repeat: true, horizon: 9}]\n")),
             "sideways"));
  CHECK(says(failureOf(with("points: [{kind: dust, box: [0, 0, 9, 9], count: 201}]\n")),
             "more than 200"));
  CHECK(says(failureOf(with(manyPieces(65, "bob"))), "65 moving pieces by day, more than 64"));
  CHECK(parseMapLayers(with(manyPieces(64, "bob"))).has_value());
  CHECK(parseMapLayers(with(manyPieces(65, "still"))).has_value());
  CHECK(says(failureOf(with("water: {shore: a, kind: sea, level: 0, along: 9}\n")), "bed"));
  CHECK(says(failureOf(with("water: {shore: a, kind: pond, level: 0, along: 9}\n")), "pond"));
}

TEST_CASE("the layers of a map load with their pictures") {
  LayeredMap map{"hours: {day: {picture: day}, night: {relight: light}}\n"
                 "cover: {picture: cover, near: 1000, far: 5000}\n"};
  map.with("day", 768, 512).with("light", 384, 256).with("cover", 384, 256);
  CHECK(map.failure() == "");
  const auto vfs = map.mount();
  const auto document = dwe::assets::loadMapDocument(vfs, "m");
  REQUIRE(document.has_value());
  const auto images = loadMapLayers(vfs, *document, MapArt::Classic);
  REQUIRE(images.has_value());
  REQUIRE(images->has_value());
  CHECK((*images)->scale == 2);
  CHECK((*images)->mapSize == glm::vec2{384.0F, 256.0F});
  CHECK((*images)->pictures.size() == 3);
  CHECK((*images)->find("light")->width == 384);
  CHECK((*images)->find("other") == nullptr);
  // Colours come multiplied by their alpha; the cover's depths do not.
  CHECK((*images)->find("light")->pixels[0] == std::byte{157});
  CHECK((*images)->find("light")->pixels[3] == std::byte{200});
  CHECK((*images)->find("cover")->pixels[0] == std::byte{200});
}

TEST_CASE("a map without layers loads as it always did") {
  MemoryFileSystem memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  memory.addFile("base/map/m/data.yaml", dwe::assets::testing::fixtureMap());
  const std::vector<std::filesystem::path> roots{"base"};
  const auto vfs = dwe::assets::VirtualFileSystem::mount(memory, roots).value();
  const auto images =
      loadMapLayers(vfs, dwe::assets::loadMapDocument(vfs, "m").value(), MapArt::Classic);
  REQUIRE(images.has_value());
  CHECK_FALSE(images->has_value());
}

TEST_CASE("the layers of a renewed look are read only with it, over its own backgrounds") {
  LayeredMap map{std::string{OnlyDay}};
  map.with("day", 768, 512);
  map.memory.addFile("art/pack.yaml", "id: art\nversion: 1.0.0\nlayer: mods\nstyle: map_art\n");
  map.memory.addFile("art/map/m/layers.yaml",
                     "points: [{kind: dust, box: [0, 0, 9, 9], count: 2}]\n");
  const std::vector<std::filesystem::path> roots{"base", "art"};
  const auto vfs = dwe::assets::VirtualFileSystem::mount(map.memory, roots).value();
  const auto document = dwe::assets::loadMapDocument(vfs, "m").value();
  const auto classic = loadMapLayers(vfs, document, MapArt::Classic);
  REQUIRE(classic.has_value());
  REQUIRE(classic->has_value());
  CHECK_FALSE((*classic)->renewed);
  CHECK((*classic)->layers.points.empty());

  MapImages drawn;
  drawn.background.width = 384;
  drawn.background.height = 256;
  drawn.background.indices.assign(std::size_t{384} * 256, std::uint8_t{1});
  drawn.backgroundVariants = {"day", "night"};
  drawn.backgroundPalettes = {{{}, {.red = 10, .alpha = 0x80}}, {{}, {.red = 3, .alpha = 0x80}}};
  const auto renewed = loadMapLayers(vfs, document, MapArt::Retail, &drawn);
  REQUIRE_MESSAGE(renewed.has_value(), (renewed ? "" : renewed.error().message));
  REQUIRE(renewed->has_value());
  const auto& [day, dusk, night] = (*renewed)->layers.hours;
  CHECK((*renewed)->renewed);
  CHECK((*renewed)->layers.points.size() == 1);
  CHECK_FALSE(dusk.has_value());
  CHECK((*renewed)->find(day->picture)->pixels[0] == std::byte{10});
  CHECK((*renewed)->find(day->picture)->pixels[3] == std::byte{255});
  CHECK((*renewed)->find(night->picture)->pixels[0] == std::byte{3});
}

TEST_CASE("a piece stands for a sprite, or shows without it, and never both of the same one") {
  const auto piece = [](const std::string& keys) {
    return parseMapLayers(std::string{OnlyDay} +
                          "pieces: [{picture: day, box: [0, 0, 4, 4], depth: 9, " + keys + "}]\n");
  };
  const auto parsed = piece("object: 1, unless: 2");
  REQUIRE(parsed.has_value());
  CHECK(parsed->pieces[0].tie == MapTie{.object = 1, .unless = 2});
  const auto same = piece("object: 2, unless: 2");
  REQUIRE_FALSE(same.has_value());
  CHECK(same.error().message.contains("with a sprite and without it"));
}

TEST_CASE("a piece shows once a trigger of the story is set, or until one is") {
  const auto piece = [](const std::string& keys) {
    return parseMapLayers(std::string{OnlyDay} +
                          "pieces: [{picture: day, box: [0, 0, 4, 4], depth: 9, " + keys + "}]\n");
  };
  const auto parsed = piece("trigger: 5, after: 727, before: 308");
  REQUIRE(parsed.has_value());
  CHECK(parsed->pieces[0].tie == MapTie{.after = 727, .before = 308});
  CHECK(parsed->pieces[0].trigger == 5);
  for (const auto& [keys, problem] :
       {std::pair{"after: 7, before: 7", "both before and after a trigger"},
        std::pair{"after: -1", "a trigger is 0 or more"}}) {
    const auto wrong = piece(keys);
    REQUIRE_FALSE(wrong.has_value());
    CHECK(wrong.error().message.contains(problem));
  }
}

TEST_CASE("a piece can be one part of a sprite that breaks up") {
  const auto piece = [](const std::string& keys) {
    return parseMapLayers(std::string{OnlyDay} +
                          "pieces: [{picture: day, box: [0, 0, 4, 4], depth: 9, " + keys + "}]\n");
  };
  const auto parsed = piece("object: 2, part: 3");
  REQUIRE(parsed.has_value());
  CHECK(parsed->pieces[0].part == 3);
  CHECK(piece("object: 2")->pieces[0].part == 0);
  for (const std::string_view wrong : {"part: 1", "object: 2, part: 0"}) {
    const auto failed = piece(std::string{wrong});
    REQUIRE_FALSE(failed.has_value());
    CHECK(failed.error().message.contains("a part is 1 or more"));
  }
}

TEST_CASE("a jet out of the map is told") {
  LayeredMap map{std::string{OnlyDay} + "pieces: [{picture: day, box: [0, 0, 4, 4], depth: 9, "
                                        "jets: [{from: [2, 87], top: 69, lands: [5, 2]}]}]\n"};
  CHECK(says(map.with("day", 768, 512).failure(), "the jet from 2, 87 is not on the map"));
}

TEST_CASE("a fall goes with a sprite as a piece does") {
  const auto fall = [](const std::string& keys) {
    return parseMapLayers(
        std::string{OnlyDay} +
        "flows: {mask: seen, falls: [{picture: day, box: [0, 0, 4, 4], speed: 9, " + keys +
        "}]}\n");
  };
  const auto parsed = fall("object: 3, after: 4");
  REQUIRE(parsed.has_value());
  CHECK(parsed->flows->list[0].tie == MapTie{.object = 3, .after = 4});
  const auto same = fall("object: 2, unless: 2");
  REQUIRE_FALSE(same.has_value());
  CHECK(same.error().message.contains("a fall cannot show"));
}

TEST_CASE("a light is in the hours' pictures unless it is apart") {
  const auto parsed =
      parseMapLayers(std::string{OnlyDay} + "lights: [{id: lamps, picture: lamps}, "
                                            "{id: signs, picture: signs, apart: true}]\n");
  REQUIRE(parsed.has_value());
  CHECK_FALSE(parsed->lights[0].apart);
  CHECK(parsed->lights[1].apart);
}

TEST_CASE("a sprite the map does not have can neither be kept nor stood for") {
  const std::string cover = std::string{OnlyDay} + "cover: {picture: cover, near: 1, far: 9}\n";
  const auto failure = [](const std::string& yaml) {
    LayeredMap map{yaml};
    return map.with("day", 768, 512).with("cover", 384, 256).failure();
  };
  CHECK(says(failure(cover + "keeps: [2]\n"), "keeps names the sprite 2"));
  CHECK(says(failure(cover + "pieces: [{picture: day, box: [0, 0, 4, 4], depth: 9, object: 7}]\n"),
             "a piece names the sprite 7"));
  CHECK(says(failure(cover + "pieces: [{picture: day, box: [0, 0, 4, 4], depth: 9, unless: 7}]\n"),
             "a piece names the sprite 7"));
}

TEST_CASE("pictures that do not fit the map are told by name") {
  CHECK(says(LayeredMap{OnlyDay}.failure(), "layers/day"));
  CHECK(says(LayeredMap{OnlyDay}.with("day", 700, 512).failure(), "700"));
  CHECK(says(LayeredMap{"hours: {day: {picture: day}, dusk: {picture: dusk}}\n"}
                 .with("day", 768, 512)
                 .with("dusk", 384, 256)
                 .failure(),
             "dusk"));
  CHECK(
      says(LayeredMap{"hours: {day: {picture: day}}\n"
                      "pieces: [{picture: sheet, box: [0, 0, 40, 40], from: [30, 0], depth: 9}]\n"}
               .with("day", 768, 512)
               .with("sheet", 100, 100)
               .failure(),
           "sheet"));
}

TEST_CASE("the day picture has up to six pixels for each of the map") {
  const auto times = [](std::uint32_t scale) {
    return LayeredMap{OnlyDay}.with("day", 384 * scale, 256 * scale).failure();
  };
  CHECK(times(6) == "");
  CHECK(says(times(7), "up to 6"));
}

TEST_CASE("the frames of a turn fit their sheet, in one row or in several") {
  const auto with = [](std::string_view frames, std::uint32_t width, std::uint32_t height) {
    return LayeredMap{
        std::format("hours: {{day: {{picture: day}}}}\npieces: [{{picture: sheet, box: "
                    "[0, 0, 10, 10], from: [0, 0], depth: 9, move: turn, {}}}]\n",
                    frames)}
        .with("day", 768, 512)
        .with("sheet", width, height)
        .failure();
  };
  CHECK(with("frames: 6", 120, 20) == "");
  CHECK(says(with("frames: 6", 80, 40), "sheet"));
  CHECK(with("frames: 6, columns: 4", 80, 40) == "");
  CHECK(says(with("frames: 6, columns: 4", 80, 20), "sheet"));
  CHECK(with("frames: 6, scale: 1", 60, 10) == "");
  CHECK(with("frames: 6, scale: 0.5", 30, 5) == "");
  CHECK(says(with("frames: 6, scale: 1", 50, 10), "at 1 pixels per background pixel"));
  CHECK(says(with("frames: 6, scale: 0.5", 24, 5), "at 0.5 pixels per background pixel"));
}

TEST_CASE("a plane covers the map wherever the camera is, or says how it hangs") {
  const auto with = [](std::string_view plane, std::uint32_t width, std::uint32_t height) {
    return LayeredMap{
        std::format("hours: {{day: {{picture: day}}}}\nfar: [{{picture: sky, {}}}]\n", plane)}
        .with("day", 768, 512)
        .with("sky", width, height)
        .failure();
  };
  CHECK(with("factor: 1", 384, 256) == "");
  CHECK(with("factor: 1", 768, 512) == "");
  CHECK(says(with("factor: 1", 500, 512), "layers/sky"));
  CHECK(says(with("factor: 0.5", 768, 512), "416x264"));
  CHECK(with("factor: 0.5", 832, 528) == "");
  CHECK(with("factor: 0.5, scale: 1", 416, 264) == "");
  CHECK(with("factor: 0.5, repeat: true", 100, 528) == "");
  CHECK(with("factor: 0.5, offset: [0, -40]", 768, 90) == "");
  CHECK(with("drift: [4, 0], repeat: true, offset: [0, -78], horizon: 110", 768, 200) == "");
  CHECK(says(with("drift: [4, 0], repeat: true, offset: [0, -78], horizon: 90", 768, 200),
             "rows 0 to 100"));
}

TEST_CASE("the shore of a map's water fits the map") {
  constexpr std::string_view Water =
      "hours: {day: {picture: day}}\nwater: {shore: shore, kind: lake, level: 0, along: 9}\n";
  CHECK(says(LayeredMap{Water}.with("day", 768, 512).with("shore", 384, 200).failure(), "shore"));
  CHECK(LayeredMap{Water}.with("day", 768, 512).with("shore", 384, 256).failure() == "");
}

TEST_CASE("the mask of what flows fits the map and shows every fall") {
  constexpr std::string_view Fall =
      "hours: {{day: {{picture: day}}}}\nwater: {{shore: shore, kind: lake, level: 0, along: 9}}\n"
      "flows: {{mask: seen, falls: [{{picture: fall, box: [{}, 0, 60, 90], speed: 90}}]}}\n";
  const auto with = [&](int left, std::uint32_t height, std::byte value,
                        std::byte water = std::byte{255}) {
    return LayeredMap{std::vformat(Fall, std::make_format_args(left))}
        .with("day", 768, 512)
        .with("fall", 90, 60)
        .with("seen", 384, height, value)
        .with("shore", 384, 256, water)
        .failure();
  };
  CHECK(with(20, 256, std::byte{200}) == "");
  CHECK(says(with(20, 200, std::byte{200}), "layers/seen"));
  CHECK(says(with(20, 256, std::byte{0}), "the fall at 20, 0 has nothing"));
  CHECK(says(with(400, 256, std::byte{200}), "the fall at 400, 0 has nothing"));
  CHECK(says(LayeredMap{std::format(Fall, 20)}.with("day", 768, 512).with("fall", 90, 60).failure(),
             "layers/seen"));
}

TEST_CASE("the picture of a current fits the map") {
  const LayeredMap map = LayeredMap{std::string{OnlyDay} + "current: {picture: way}\n"};
  CHECK(LayeredMap{map}.with("day", 768, 512).with("way", 384, 256).failure() == "");
  CHECK(says(LayeredMap{map}.with("day", 768, 512).with("way", 300, 256).failure(), "layers/way"));
}

TEST_CASE("a piece over a whole picture of an hour needs its own light") {
  constexpr std::string_view Piece =
      "pieces: [{picture: sheet, box: [0, 0, 40, 40], from: [0, 0], depth: 9}]\n";
  const auto with = [&](std::string_view night) {
    return LayeredMap{std::format("hours: {{day: {{picture: day}}, night: {}}}\n{}", night, Piece)}
        .with("day", 768, 512)
        .with("night", 768, 512)
        .with("light", 384, 256)
        .with("sheet", 100, 100)
        .failure();
  };
  CHECK(says(with("{picture: night}"), "sheet needs its own picture"));
  CHECK(with("{picture: night, relight: light, top: 2}") == "");
  CHECK(with("{relight: light, top: 2}") == "");
}

TEST_CASE("a layers.yaml belongs to its map, a pack's in the pack's folder") {
  const auto mapOf = [](std::string_view id) { return mapOfLayers(AssetId::parse(id).value()); };
  CHECK(mapOf("map/m/layers") == "m");
  CHECK(mapOf("map/folder/m/layers") == "folder:m");
  CHECK_FALSE(mapOf("map/m/data").has_value());
  CHECK_FALSE(mapOf("map/a/b/c/layers").has_value());
}

TEST_CASE("the reduced picture gets the hours it lacks, unless the map has one light") {
  MapImages images;
  images.backgroundVariants = {"day"};
  images.backgroundPalettes.resize(1);
  dwe::assets::addLayerHours(images, parseMapLayers(OnlyDay).value());
  CHECK(images.backgroundPalettes.size() == 1);
  dwe::assets::addLayerHours(images, parseMapLayers(Everything).value());
  CHECK(images.backgroundPalettes.size() == 3);
  CHECK(images.backgroundVariants == std::vector<std::string>{"day", "dusk", "night"});

  MapImages twoHours;
  twoHours.backgroundVariants = {"day", "night"};
  twoHours.backgroundPalettes = {{{.red = 1}}, {{.red = 9}}};
  dwe::assets::addLayerHours(twoHours, parseMapLayers(Everything).value());
  CHECK(twoHours.backgroundVariants == std::vector<std::string>{"day", "dusk", "night"});
  CHECK(twoHours.backgroundPalettes[1] == twoHours.backgroundPalettes[0]);
  CHECK(twoHours.backgroundPalettes[2][0].red == 9);
}
