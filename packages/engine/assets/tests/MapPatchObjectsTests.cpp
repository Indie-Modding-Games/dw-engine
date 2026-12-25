#include <AssetsMapPatch.hpp>
#include <MapDocument.hpp>

#include <doctest/doctest.h>

#include <array>
#include <format>
#include <span>
#include <string>
#include <utility>

#include "AssetsTestValues.hpp"
#include "map_documents.hpp"

using dwe::assets::MapObjects;
using dwe::assets::MapPatchText;
using dwe::assets::testing::errorOf;
using dwe::assets::testing::fixtureMap;
using dwe::assets::testing::Objects;
using dwe::assets::testing::patchOf;

namespace {

// What the fixture's objects are after the patches; empty when they do not load.
MapObjects patched(std::span<const MapPatchText> patches) {
  auto map = dwe::assets::patchMapDocument(fixtureMap(Objects), patches);
  CHECK_MESSAGE(map.has_value(), errorOf(map));
  return map && map->objects ? std::move(*map->objects) : MapObjects{};
}

} // namespace

TEST_CASE("map patches add sprites and instances, each patch counting its own sprites from 0") {
  const auto light = [](int texX, int x) {
    return patchOf(std::format(
        "objects:\n  sprites_add:\n"
        "  - {{tex_x: {}, tex_y: 0, width: 8, height: 8, position: {{x: 0, y: 0, z: 0}}, clut: 20, "
        "transparency: 1}}\n"
        "  instances_add:\n"
        "  - {{frames: [{{sprite: 0, time: 5}}, {{sprite: -2, time: 9}}], x: {}, y: 7, flag: 1}}\n",
        texX, x));
  };
  const std::array patches{light(256, 30), light(512, 40)};
  const auto [sprites, instances] = patched(patches);
  REQUIRE(sprites.size() == 3);
  CHECK(sprites[0].texX == 96);
  CHECK(sprites[1].texX == 256);
  CHECK(sprites[2].texX == 512);
  REQUIRE(instances.size() == 3);
  CHECK(instances[0].x == 392);
  CHECK(instances[0].frames[0].sprite == 0);
  CHECK(instances[1].x == 30);
  CHECK(instances[1].frames[0].sprite == 1);
  CHECK(instances[1].frames[1].sprite == dwe::assets::MapSpriteFrame::BlankSprite);
  CHECK(instances[2].x == 40);
  CHECK(instances[2].frames[0].sprite == 2);
}

TEST_CASE("an added instance shows only sprites its own patch adds") {
  const std::array patches{patchOf("objects:\n  instances_add:\n"
                                   "  - {frames: [{sprite: 0, time: 5}], x: 1, y: 7, flag: 0}\n")};
  const std::string error = errorOf(dwe::assets::patchMapDocument(fixtureMap(Objects), patches));
  CHECK(error.starts_with("patch mods/patch.yaml"));
  CHECK(error.contains("sprite 0, but the patch adds 0 sprites"));
  CHECK_FALSE(dwe::assets::checkMapPatch("objects: {sprites_add: [3]}\n").has_value());
}
