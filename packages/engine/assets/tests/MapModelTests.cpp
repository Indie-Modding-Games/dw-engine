#include <FileSystem.hpp>
#include <ModelData.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <string_view>
#include <vector>

#include "glb_builder.hpp"

using dwe::assets::testing::GlbBuilder;

TEST_CASE("a renewed map takes the renewed art's model, and the game's when that does not load") {
  using dwe::assets::loadMapModel;
  dwe::assets::MemoryFileSystem files;
  const auto named = [](std::string_view name) {
    return GlbBuilder{}.build(std::format(R"({{"nodes":[{{"name":"{}"}}]}})", name));
  };
  files.addFile("base/pack.yaml", std::string_view{"id: base\nversion: 1.0.0\nlayer: base\n"});
  files.addFile("base/model/box.glb", named("base"));
  files.addFile("art/pack.yaml", std::string_view{"id: art\nversion: 1.0.0\nlayer: mods\n"
                                                  "style: map_art\napi: \"1.x\"\n"});
  files.addFile("art/model/box.glb", named("art"));
  const auto box = dwe::assets::AssetId::parse("model/box").value();
  const auto nameWith = [&](bool renewed) {
    const auto vfs = dwe::assets::VirtualFileSystem::mount(
        files, std::vector<std::filesystem::path>{"base", "art"});
    REQUIRE(vfs.has_value());
    const auto model = loadMapModel(*vfs, box, renewed);
    REQUIRE(model.has_value());
    return model->nodes.front().name;
  };
  CHECK(nameWith(true) == "art");
  CHECK(nameWith(false) == "base");
  files.addFile("art/model/box.glb", std::string_view{"no model"});
  CHECK(nameWith(true) == "base");
}
