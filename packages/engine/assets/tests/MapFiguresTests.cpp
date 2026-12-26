#include <AssetsMapPatch.hpp>
#include <MapDocument.hpp>

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "AssetsTestValues.hpp"
#include "map_documents.hpp"

using dwe::assets::figureKeyOf;
using dwe::assets::MapPatchText;
using dwe::assets::testing::errorOf;
using dwe::assets::testing::fixtureMap;
using dwe::assets::testing::patchOf;

namespace {

constexpr std::string_view Crate =
    "{id: crate, model: \"figure/crate\", position: {x: 100, y: 0, z: -300}, radius: 90}";

std::string mapWithFigures(std::string_view figures) {
  return fixtureMap() + "figures: [" + std::string{figures} + "]\n";
}

std::string problemWith(std::string_view figures) {
  return errorOf(dwe::assets::parseMapDocument(mapWithFigures(figures)));
}

} // namespace

TEST_CASE("a map without figures has none") {
  const auto map = dwe::assets::parseMapDocument(fixtureMap());
  REQUIRE_MESSAGE(map.has_value(), errorOf(map));
  CHECK(map->figures.empty());
}

TEST_CASE("a figure needs an id, a model, a place and a radius; the rest has defaults") {
  const auto map = dwe::assets::parseMapDocument(mapWithFigures(Crate));
  REQUIRE_MESSAGE(map.has_value(), errorOf(map));
  REQUIRE(map->figures.size() == 1);
  const auto& crate = map->figures.front();
  CHECK(crate.id == "crate");
  CHECK(crate.model == "figure/crate");
  CHECK(crate.position.z == -300);
  CHECK(crate.radius == 90);
  CHECK(crate.rotation == 0);
  CHECK(crate.section == 0);
  CHECK(crate.pace == 20);
  CHECK_FALSE(crate.stays);
  CHECK(crate.push.steps.empty());
  CHECK(crate.hop == 0);
  CHECK_FALSE(crate.ride.has_value());
}

TEST_CASE("a figure the engine could not place is an error of the map") {
  const auto with = [](std::string_view model, std::string_view rest) {
    return problemWith("{id: a, model: \"" + std::string{model} +
                       "\", position: {x: 0, y: 0, z: 0}, " + std::string{rest} + "}");
  };
  CHECK(with("Not An Id", "radius: 90").contains("asset id"));
  CHECK(with("figure/a", "radius: 0").contains("above 0"));
  CHECK(with("figure/a", "radius: 9, pace: 0").contains("above 0"));
  CHECK(with("figure/a", "radius: 9, section: 256").contains("section"));
  CHECK(with("figure/a", "radius: 9, push: {steps: [{x: 0, z: 0}]}").contains("nowhere"));
  CHECK(with("figure/a", "radius: 9, push: {steps: [{x: 9, z: 0}], section: -1}")
            .contains("section"));
  CHECK_FALSE(with("figure/a", "radius: 9, push: {section: 128}").empty());
  CHECK(with("figure/a", "radius: 9, hop: -1").contains("above 0"));
  const auto ridden = [&with](const std::string& rest) {
    return with("figure/a", "radius: 9, ride: {seat: {x: 0, y: 0, z: 0}, " + rest + "}");
  };
  CHECK(ridden("steps: [{x: 0, z: 0}], mark: figure/m, chosen: figure/c").contains("nowhere"));
  CHECK(ridden("steps: [], mark: \"\", chosen: figure/c").contains("marks"));
  CHECK(ridden("steps: [], mark: figure/m, chosen: figure/c, section: 256").contains("section"));
  CHECK_FALSE(ridden("steps: []").empty());
  CHECK(problemWith(std::string{Crate} + ", " + std::string{Crate}).contains("already"));
}

TEST_CASE("a figure that is pushed names its steps and the section of its landing") {
  const auto map = dwe::assets::parseMapDocument(
      mapWithFigures("{id: a, model: \"figure/a\", position: {x: 0, y: 0, z: 0}, radius: 9, "
                     "push: {steps: [{x: 0, z: 625}, {x: -625, z: 0}], section: 160}}"));
  REQUIRE_MESSAGE(map.has_value(), errorOf(map));
  const auto& push = map->figures.front().push;
  CHECK(push.steps == std::vector<glm::ivec2>{{0, 625}, {-625, 0}});
  CHECK(push.section == 160);
}

TEST_CASE("a figure that is ridden names its seat, its steps and its marks") {
  const auto map = dwe::assets::parseMapDocument(
      mapWithFigures("{id: a, model: \"figure/a\", position: {x: 0, y: 0, z: 0}, radius: 9, "
                     "hop: 250, ride: {seat: {x: 0, y: -348, z: -130}, clip: 12, section: 161, "
                     "steps: [{x: 625, z: 1250}], mark: figure/m, chosen: figure/c}}"));
  REQUIRE_MESSAGE(map.has_value(), errorOf(map));
  const auto& figure = map->figures.front();
  CHECK(figure.hop == 250);
  REQUIRE(figure.ride.has_value());
  CHECK(figure.ride->seat == glm::ivec3{0, -348, -130});
  CHECK(figure.ride->clip == 12U);
  CHECK(figure.ride->steps == std::vector<glm::ivec2>{{625, 1250}});
  CHECK(figure.ride->mark == "figure/m");
  CHECK(figure.ride->chosen == "figure/c");
  CHECK(figure.ride->section == 161);
}

TEST_CASE("map patches add whole figures after the map's own") {
  const std::array<MapPatchText, 1> patches{
      patchOf("figures_add:\n"
              "  - {id: lamp, model: \"figure/lamp\", position: {x: 0, y: 0, z: 0}, radius: 40, "
              "section: 128, rotation: 1024, pace: 8, stays: true}\n")};
  const auto map = dwe::assets::patchMapDocument(mapWithFigures(Crate), patches);
  REQUIRE_MESSAGE(map.has_value(), errorOf(map));
  REQUIRE(map->figures.size() == 2);
  CHECK(map->figures[0].id == "crate");
  CHECK(map->figures[1].id == "lamp");
  CHECK(map->figures[1].section == 128);
  CHECK(map->figures[1].stays);
  const auto sections = dwe::assets::mapPatchSections(patches[0].text);
  REQUIRE(sections.has_value());
  CHECK(sections->figures);
  CHECK_FALSE(sections->onlyCollision());
}

TEST_CASE("a patch cannot bring a figure the map already has") {
  const std::array<MapPatchText, 1> patches{patchOf("figures_add: [" + std::string{Crate} + "]\n")};
  CHECK(errorOf(dwe::assets::patchMapDocument(mapWithFigures(Crate), patches)).contains("already"));
}

TEST_CASE("a figure's number never changes: saves and messages carry it") {
  CHECK(figureKeyOf("a") == static_cast<int>(0xE40C292CU));
  CHECK(figureKeyOf("crate") != figureKeyOf("lamp"));
}
