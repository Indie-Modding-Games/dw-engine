#include <AssetId.hpp>
#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <MapImages.hpp>
#include <ModelData.hpp>
#include <RenderMapScene.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "map/PropModels.hpp"
#include "packages/engine/assets/tests/LayeredMap.hpp"
#include "packages/engine/assets/tests/PalettePng.hpp"
#include "packages/engine/assets/tests/glb_builder.hpp"
#include "packages/engine/assets/tests/map_documents.hpp"

namespace dwe::app {
namespace {

using assets::MapArt;

constexpr std::uint32_t TownWidth = 384;
constexpr std::uint32_t TownHeight = 256;
constexpr std::byte GameRed{200};

// The background the game has: one colour by palette.
std::vector<std::byte> gamePicture() {
  constexpr std::array<assets::testing::PaletteColor, 2> Colors{
      {{0, 0, 0}, {std::to_integer<unsigned char>(GameRed), 0, 0}}};
  return assets::testing::flatPalettePng(TownWidth, TownHeight, 1, Colors);
}

// A model as high as `height`, to tell one from another by its crown.
std::vector<std::byte> modelOfHeight(float height) {
  assets::testing::GlbBuilder glb;
  const int positions = glb.addFloats({0, 0, 0, 1, height, 0, 0, height, 1}, "VEC3", 3,
                                      std::format(R"(,"min":[0,0,0],"max":[1,{},1])", height));
  const int normals = glb.addFloats({0, 0, 1, 0, 0, 1, 0, 0, 1}, "VEC3", 3);
  const std::array<std::uint16_t, 3> corners{0, 1, 2};
  const int indices =
      glb.addAccessor(std::span<const std::uint16_t>{corners},
                      assets::testing::GlbBuilder::UnsignedShort, "SCALAR", corners.size());
  return glb.build(std::format(
      R"({{"nodes":[{{"name":"model","mesh":0}}],"meshes":[{{"primitives":[{{"attributes":)"
      R"({{"POSITION":{},"NORMAL":{}}},"indices":{}}}]}}]}})",
      positions, normals, indices));
}

constexpr float GameHeight = 10.0F;
constexpr float RenewedHeight = 20.0F;

// Two maps with the same props, and a map art pack that has only the town and only the box.
void addTwoMaps(assets::MemoryFileSystem& memory) {
  memory.addFile("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  for (const std::string_view map : {"town", "cave"}) {
    memory.addFile(std::format("base/map/{}/data.yaml", map), assets::testing::fixtureMap());
    memory.addFile(std::format("base/map/{}/background_day.png", map), gamePicture());
  }
  memory.addFile("base/model/box.glb", modelOfHeight(GameHeight));
  memory.addFile("base/model/chair.glb", modelOfHeight(GameHeight));
  memory.addFile("art/pack.yaml", "id: art\nversion: 1.0.0\nlayer: mods\nstyle: map_art\n");
  const assets::Image twice{
      .width = 2 * TownWidth,
      .height = 2 * TownHeight,
      .pixels = std::vector<std::byte>(std::size_t{16} * TownWidth * TownHeight, std::byte{255})};
  memory.addFile("art/map/town/background_day.png", assets::encodePng(twice).value());
  memory.addFile("art/model/box.glb", modelOfHeight(RenewedHeight));
}

// The town entered with a pack without a style beside the map art pack.
render::MapSceneData townWithStory(int priority, std::string_view layers, MapArt art) {
  assets::MemoryFileSystem memory;
  addTwoMaps(memory);
  memory.addFile("story/pack.yaml",
                 std::format("id: story\nversion: 1.0.0\nlayer: mods\npriority: {}\n", priority));
  memory.addFile("story/map/town/layers.yaml", layers);
  memory.addFile("story/map/town/layers/day.png",
                 assets::testing::layerPicture(2 * TownWidth, 2 * TownHeight));
  const auto files = assets::VirtualFileSystem::mount(
                         memory, std::vector<std::filesystem::path>{"base", "art", "story"})
                         .value();
  auto scene = render::loadMapSceneData(files, "town", {}, art);
  REQUIRE_MESSAGE(scene.has_value(), (scene ? "" : scene.error().message));
  return std::move(*scene);
}

struct Props {
  assets::MemoryFileSystem memory;
  assets::VirtualFileSystem files = [this] {
    addTwoMaps(memory);
    return assets::VirtualFileSystem::mount(memory,
                                            std::vector<std::filesystem::path>{"base", "art"})
        .value();
  }();
  PropModels models;
  std::uint32_t uploads = 0;

  // The height of the model drawn on this map entered with this art.
  float height(std::string_view model, std::string_view map, MapArt art) {
    const auto scene = render::loadMapSceneData(files, map, {}, art);
    REQUIRE_MESSAGE(scene.has_value(), (scene ? "" : scene.error().message));
    const auto id = assets::AssetId::parse(model).value();
    const PropModel& drawn =
        models.of(files, id, scene->renewed,
                  [this](const assets::ModelData&) -> core::Result<render::ModelHandle> {
                    return render::ModelHandle{.index = uploads++};
                  });
    REQUIRE(drawn.handle.has_value());
    REQUIRE(drawn.crown.has_value());
    CHECK(models.find(files, id, scene->renewed) == &drawn);
    return drawn.crown->high.y;
  }
};

} // namespace

TEST_CASE("a prop is the renewed art's only where that art draws the map, whatever it was before") {
  Props props;
  CHECK(props.height("model/box", "town", MapArt::Retail) == RenewedHeight);
  CHECK(props.height("model/box", "town", MapArt::Classic) == GameHeight);
  CHECK(props.height("model/box", "town", MapArt::Retail) == RenewedHeight);
  CHECK(props.height("model/box", "cave", MapArt::Retail) == GameHeight);
  CHECK(props.uploads == 2);
}

TEST_CASE("a map with layers of a pack over the renewed art is drawn as that art's are") {
  const auto over = townWithStory(1, "hours: {day: {picture: day}}\n", MapArt::Retail);
  CHECK(over.renewed);
  CHECK(over.images.finished);
  CHECK(over.layers.has_value());
  CHECK_FALSE(over.images.replacement.has_value());
  // Under it, the art's background is what is drawn.
  const auto under = townWithStory(-1, "hours: {day: {picture: day}}\n", MapArt::Retail);
  CHECK(under.renewed);
  CHECK_FALSE(under.layers.has_value());
  CHECK(under.images.replacement.has_value());
  const auto classic = townWithStory(1, "hours: {day: {picture: day}}\n", MapArt::Classic);
  CHECK_FALSE(classic.renewed);
  CHECK(classic.layers.has_value());
}

TEST_CASE("layers over the renewed art that have no day lie on the game's background") {
  const auto scene =
      townWithStory(1, "points: [{kind: dust, box: [0, 0, 9, 9], count: 2}]\n", MapArt::Retail);
  REQUIRE(scene.layers.has_value());
  const auto& day = scene.layers->layers.hours[assets::DayHour];
  REQUIRE(day.has_value());
  CHECK(scene.layers->find(day->picture)->pixels[0] == GameRed);
}

TEST_CASE("a prop the renewed art has no model of is the game's, loaded once for both arts") {
  Props props;
  CHECK(props.height("model/chair", "town", MapArt::Retail) == GameHeight);
  CHECK(props.height("model/chair", "town", MapArt::Classic) == GameHeight);
  CHECK(props.uploads == 1);
}

TEST_CASE("a prop whose model does not load is asked for once") {
  Props props;
  const auto id = assets::AssetId::parse("model/nothing").value();
  CHECK(props.models.find(props.files, id, false) == nullptr);
  for (int time = 0; time < 2; ++time) {
    const PropModel& none = props.models.of(
        props.files, id, false, [](const assets::ModelData&) -> core::Result<render::ModelHandle> {
          return core::fail("never asked");
        });
    CHECK_FALSE(none.handle.has_value());
  }
}

} // namespace dwe::app
