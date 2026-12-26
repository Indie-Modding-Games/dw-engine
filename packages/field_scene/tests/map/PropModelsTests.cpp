#include <AssetId.hpp>
#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <FileSystem.hpp>
#include <MapImages.hpp>
#include <ModelData.hpp>
#include <RenderMapScene.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>
#include <lodepng.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "map/PropModels.hpp"
#include "packages/engine/assets/tests/glb_builder.hpp"
#include "packages/engine/assets/tests/map_documents.hpp"

namespace dwe::app {
namespace {

using assets::MapArt;

constexpr std::uint32_t TownWidth = 384;
constexpr std::uint32_t TownHeight = 256;

// The background the game has: one colour by palette.
std::vector<std::byte> gamePicture() {
  lodepng::State state;
  for (const unsigned char red : {std::uint8_t{0}, std::uint8_t{200}}) {
    REQUIRE(lodepng_palette_add(&state.info_png.color, red, 0, 0, 255) == 0);
    REQUIRE(lodepng_palette_add(&state.info_raw, red, 0, 0, 255) == 0);
  }
  state.info_png.color.colortype = LCT_PALETTE;
  state.info_png.color.bitdepth = 8;
  state.info_raw.colortype = LCT_PALETTE;
  state.info_raw.bitdepth = 8;
  state.encoder.auto_convert = 0;
  std::vector<unsigned char> png;
  const std::vector<unsigned char> pixels(std::size_t{TownWidth} * TownHeight, 1);
  REQUIRE(lodepng::encode(png, pixels, TownWidth, TownHeight, state) == 0);
  const auto bytes = std::as_bytes(std::span{png});
  return {bytes.begin(), bytes.end()};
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
