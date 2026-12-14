#include <CoreYaml.hpp>
#include <ModelData.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "actors/TamerLooks.hpp"
#include "packages/formats/tests/schema_check.hpp"

using dwe::app::dressModel;
using dwe::app::lookModel;
using dwe::app::parseTamerLooks;
using dwe::app::TamerLookBook;
using dwe::app::wornParts;
using dwe::assets::ModelData;

namespace {

// Neutral test parts: a recolour, a hidden material, an added model and a whole other body.
constexpr std::string_view Parts = R"(parts:
  - {id: test_red_shirt, slot: shirt, name: test.red_shirt,
     recolor: [{from: "#204080", to: "#802020", range: 8, materials: [shirt]}]}
  - {id: test_no_pack, slot: backpack, name: test.no_pack, hide: [pack]}
  - {id: test_cap, slot: hairstyle, name: test.cap, add: models/test/cap}
  - {id: test_tall, slot: body, name: test.tall, model: models/test/tall}
)";

dwe::assets::Image image(std::byte red, std::byte green, std::byte blue) {
  return {.width = 1, .height = 1, .pixels = {red, green, blue, std::byte{255}}};
}

dwe::assets::ModelPrimitive primitive(std::uint32_t material) {
  dwe::assets::ModelPrimitive made;
  made.material = material;
  return made;
}

ModelData tamer() {
  ModelData model;
  model.images = {image(std::byte{0x22}, std::byte{0x40}, std::byte{0x7e}),
                  image(std::byte{0x22}, std::byte{0x40}, std::byte{0x7e})};
  model.materials.resize(2);
  model.materials[0].name = "shirt";
  model.materials[0].image = 0;
  model.materials[1].name = "pack";
  model.materials[1].image = 1;
  model.primitives = {primitive(0), primitive(1)};
  return model;
}

ModelData cap() {
  ModelData model;
  model.images = {image(std::byte{1}, std::byte{2}, std::byte{3})};
  model.materials.resize(1);
  model.materials[0].name = "cap";
  model.materials[0].image = 0;
  model.primitives = {primitive(0)};
  return model;
}

} // namespace

TEST_CASE("the look table reads its parts and matches its schema") {
  const auto book = parseTamerLooks(Parts);
  REQUIRE(book.has_value());
  CHECK(book->parts.size() == 4);
  CHECK(book->partsOf("shirt").size() == 1);
  CHECK(book->find("test_cap")->add == std::string{"models/test/cap"});
  const auto document = dwe::core::parseYaml(Parts);
  REQUIRE(document.has_value());
  CHECK(dwe::formats::test::checkAgainstSchema(*document, "tamer_looks").empty());

  CHECK_FALSE(parseTamerLooks("parts: [{id: a, slot: hat, name: b}]\n").has_value());
  CHECK_FALSE(
      parseTamerLooks(
          "parts: [{id: a, slot: shirt, name: b, recolor: [{from: red, to: \"#000000\"}]}]\n")
          .has_value());
}

TEST_CASE("a look wears its parts by slot and dresses the model") {
  const auto book = parseTamerLooks(Parts);
  REQUIRE(book.has_value());
  const auto worn = wornParts(*book, {{"shirt", "test_red_shirt"},
                                      {"backpack", "test_no_pack"},
                                      {"face", "test_cap"},
                                      {"shoes", "nowhere"}});
  REQUIRE(worn.size() == 2);
  CHECK_FALSE(lookModel(worn).has_value());
  CHECK(lookModel(wornParts(*book, {{"body", "test_tall"}})) == std::string{"models/test/tall"});

  ModelData model = tamer();
  REQUIRE(dressModel(model, worn, [](std::string_view) {
            return dwe::core::Result<ModelData>{};
          }).has_value());
  CHECK(model.primitives.size() == 1);
  CHECK(model.images[0].pixels[0] == std::byte{0x82});
  CHECK(model.images[0].pixels[2] == std::byte{0x1e});
  CHECK(model.images[1].pixels[0] == std::byte{0x22});

  ModelData capped = tamer();
  const auto capPart = wornParts(*book, {{"hairstyle", "test_cap"}});
  REQUIRE(dressModel(capped, capPart, [](std::string_view) {
            return dwe::core::Result<ModelData>{cap()};
          }).has_value());
  CHECK(capped.primitives.size() == 3);
  CHECK(capped.primitives[2].material == 2);
  CHECK(capped.materials[2].image == 2u);

  ModelData kept = tamer();
  const auto other = [](std::string_view) {
    ModelData rigged = cap();
    rigged.nodes.resize(1);
    return dwe::core::Result<ModelData>{rigged};
  };
  CHECK_FALSE(dressModel(kept, capPart, other).has_value());
  CHECK(kept.primitives.size() == 2);
}
