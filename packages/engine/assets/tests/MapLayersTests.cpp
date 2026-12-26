#include <AssetsContentCheck.hpp>
#include <AssetsImage.hpp>
#include <FileSystem.hpp>
#include <MapDocument.hpp>
#include <MapFallFoot.hpp>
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
#include <vector>

#include "map_documents.hpp"

using dwe::assets::AssetId;
using dwe::assets::fallFoot;
using dwe::assets::Image;
using dwe::assets::loadMapLayers;
using dwe::assets::MapArt;
using dwe::assets::MapFlow;
using dwe::assets::MapImages;
using dwe::assets::mapOfLayers;
using dwe::assets::MapPieceMove;
using dwe::assets::MapPointKind;
using dwe::assets::MapTie;
using dwe::assets::MapWaterKind;
using dwe::assets::MemoryFileSystem;
using dwe::assets::parseMapLayers;

namespace {

constexpr std::string_view OnlyDay = "hours: {day: {picture: day}}\n";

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
- {picture: wheel, box: [0, 0, 16, 16], from: [0, 0], depth: 900, move: turn, frames: 10, trigger: 813}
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

std::vector<std::byte> picture(std::uint32_t width, std::uint32_t height,
                               std::byte value = std::byte{200}) {
  Image image{.width = width, .height = height, .pixels = {}};
  image.pixels.assign(std::size_t{width} * height * 4, value);
  return dwe::assets::encodePng(image).value();
}

// The fixture map is 3 x 2 tiles: 384 x 256 background pixels.
struct LayeredMap {
  MemoryFileSystem memory;

  explicit LayeredMap(std::string_view yaml) {
    memory.addFile("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
    memory.addFile("base/map/m/data.yaml", dwe::assets::testing::fixtureMap());
    memory.addFile("base/map/m/layers.yaml", yaml);
  }

  LayeredMap& with(std::string_view name, std::uint32_t width, std::uint32_t height,
                   std::byte value = std::byte{200}) {
    memory.addFile(std::format("base/map/m/layers/{}.png", name), picture(width, height, value));
    return *this;
  }

  dwe::assets::VirtualFileSystem mount() {
    const std::vector<std::filesystem::path> roots{"base"};
    return dwe::assets::VirtualFileSystem::mount(memory, roots).value();
  }

  std::string failure() {
    const auto vfs = mount();
    const auto layers =
        dwe::assets::checkMapLayers(vfs, AssetId::parse("map/m/layers").value(), MapArt::Classic);
    return layers ? "" : layers.error().message;
  }
};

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
  REQUIRE(layers->pieces.size() == 3);
  CHECK(layers->pieces[0].move == MapPieceMove::Swing);
  CHECK(layers->pieces[0].picture[2] == "sheet_night");
  CHECK(layers->pieces[0].from == glm::vec2{0.0F, 8.0F});
  CHECK(layers->pieces[1].amount == glm::vec2{0.0F, 3.0F});
  CHECK(layers->pieces[1].foot == glm::vec2{14.0F, 26.0F});
  CHECK(layers->pieces[2].frames == 10);
  CHECK(layers->pieces[2].trigger == 813);
  CHECK(layers->pieces[1].shy == 30.0F);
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
  CHECK(says(failureOf(with("far: [{picture: a, drift: [1, 0], horizon: 9}]\n")), "sideways"));
  CHECK(says(failureOf(with("far: [{picture: a, drift: [1, 1], repeat: true, horizon: 9}]\n")),
             "sideways"));
  CHECK(says(failureOf(with("points: [{kind: dust, box: [0, 0, 9, 9], count: 201}]\n")),
             "more than 200"));
  CHECK(says(failureOf(with(manyPieces(65, "bob"))), "65 moving pieces, more than 64"));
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
  const auto parsed = fall("object: 3");
  REQUIRE(parsed.has_value());
  CHECK(parsed->flows->list[0].tie == MapTie{.object = 3});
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

TEST_CASE("a layers.yaml says how its falls and whirls go") {
  const auto layers = parseMapLayers("hours: {day: {picture: day}}\n"
                                     "flows:\n"
                                     "  mask: seen\n"
                                     "  falls: [{picture: fall, box: [8, 9, 60, 120], speed: 90}]\n"
                                     "  whirls: [{centre: [200, 100], radius: [50, 30],"
                                     " eye: [200, 110], speed: -0.1}]\n");
  REQUIRE_MESSAGE(layers.has_value(), (layers ? "" : layers.error().message));
  REQUIRE(layers->flows.has_value());
  CHECK(layers->flows->mask == "seen");
  REQUIRE(layers->flows->list.size() == 2);
  const auto& fall = layers->flows->list.front();
  CHECK(fall.length == 120.0F);
  CHECK_FALSE(fall.whirl.has_value());
  const auto& pool = layers->flows->list.back();
  CHECK(pool.position == glm::vec2{150.0F, 70.0F});
  CHECK(pool.size == glm::vec2{100.0F, 60.0F});
  CHECK(pool.speed == -0.1F);
  REQUIRE(pool.whirl.has_value());
  CHECK(pool.whirl->eye == glm::vec2{200.0F, 110.0F});
}

TEST_CASE("falls and whirls that cannot be are told") {
  const auto failure = [](std::string_view flows) {
    const auto layers = parseMapLayers(
        std::format("hours: {{day: {{picture: day}}}}\nflows: {{mask: seen{}}}\n", flows));
    return layers ? "" : layers.error().message;
  };
  CHECK(says(failure(""), "1 to 16"));
  std::string many = ", falls: [";
  for (int fall = 0; fall < 17; ++fall) {
    many += "{picture: fall, box: [0, 0, 9, 9], speed: 1},";
  }
  CHECK(says(failure(many + "]"), "17"));
  CHECK(says(failure(", whirls: [{centre: [9, 9], radius: [0, 9], speed: 0.1}]"), "over 0"));
  CHECK(says(failure(", whirls: [{centre: [9, 9], radius: [9, 9], eye: [9, 20], "
                     "speed: 0.1}]"),
             "inside its rim"));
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
  CHECK(says(with(20, 256, std::byte{200}, std::byte{0}), "lands at 50, 90"));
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

TEST_CASE("the foot of a fall is the line its columns end on") {
  Image mask{.width = 40, .height = 40, .pixels = std::vector<std::byte>(40 * 40 * 4)};
  // Ten columns that end one lower each two, and one that something hides from half way.
  for (std::size_t column = 10; column < 20; ++column) {
    const std::size_t end = column == 15 ? 12 : 30 + ((column - 10) / 2);
    for (std::size_t row = 4; row < end; ++row) {
      mask.pixels[((row * 40) + column) * 4] = std::byte{255};
    }
  }
  const MapFlow fall{.position = {4.0F, 1.0F}, .size = {10.0F, 18.0F}};
  const auto foot = fallFoot(mask, 2.0F, fall);
  REQUIRE(foot.has_value());
  CHECK(foot->left.x == doctest::Approx(5.0F));
  CHECK(foot->right.x == doctest::Approx(10.0F));
  CHECK(foot->left.y == doctest::Approx(15.0F).epsilon(0.03));
  CHECK(foot->right.y == doctest::Approx(17.0F).epsilon(0.03));
  CHECK_FALSE(fallFoot(Image{.width = 40, .height = 40, .pixels = std::vector<std::byte>(6400)},
                       2.0F, fall));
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
