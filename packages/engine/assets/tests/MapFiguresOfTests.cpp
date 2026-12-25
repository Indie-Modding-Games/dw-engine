// Two maps that are one place, such as by day and by night, with the same figures (figures_of).
#include <AssetsContentCheck.hpp>
#include <FileSystem.hpp>
#include <MapDocument.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "AssetsTestValues.hpp"
#include "map_documents.hpp"

using dwe::assets::MemoryFileSystem;
using dwe::assets::PackLocation;
using dwe::assets::PackOrigin;
using dwe::assets::VirtualFileSystem;
using dwe::assets::testing::errorOf;
using dwe::assets::testing::fixtureMap;

namespace {

constexpr std::string_view OfDay = "figures_of: day\n";

// A crate in the middle of the fixture, pushed 1000 at a time to the camera's right.
std::string dayMap() {
  return fixtureMap() + "figures: [{id: crate, model: \"figure/crate\", "
                        "position: {x: 50, y: 0, z: 50}, radius: 90, "
                        "push: {steps: [{x: 1000, z: 0}]}}]\n";
}

// The fixture with one cell of the row of the crate's way changed.
std::string withCell(std::string map, std::size_t row, std::size_t column, char cell) {
  std::size_t at =
      map.find("  rows:\n", map.find("collision:")) + std::string_view{"  rows:\n"}.size();
  for (std::size_t line = 0; line < row; ++line) {
    at = map.find('\n', at) + 1;
  }
  map[map.find('"', at) + 1 + column] = cell;
  return map;
}

struct TwoMaps {
  MemoryFileSystem memory;

  TwoMaps(const std::string& day, const std::string& night) {
    memory.addFile("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
    memory.addFile("base/map/day/data.yaml", day);
    memory.addFile("base/map/night/data.yaml", night);
    memory.addFile("mod/pack.yaml", "id: my_mod\nversion: 1.0.0\nlayer: mods\n");
  }
  [[nodiscard]] VirtualFileSystem mounted() const {
    const std::array locations{
        PackLocation{.fileSystem = &memory, .root = "base", .origin = PackOrigin::Engine},
        PackLocation{.fileSystem = &memory, .root = "mod", .origin = PackOrigin::Mod}};
    auto vfs = VirtualFileSystem::mount(locations);
    REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
    return std::move(*vfs);
  }
  // What the content check says of the night map's data, or nothing.
  [[nodiscard]] std::string problem() const {
    const VirtualFileSystem vfs = mounted();
    for (const dwe::assets::ContentProblem& found : dwe::assets::checkContent(vfs)) {
      if (found.id.str() == "map/night/data") {
        return found.message;
      }
    }
    return {};
  }
};

} // namespace

TEST_CASE("a map with figures_of has the figures of that map, its patches' too") {
  TwoMaps maps{dayMap(), fixtureMap() + std::string{OfDay}};
  maps.memory.addFile("mod/map/day/patch.yaml",
                      "figures_add: [{id: lamp, model: \"figure/lamp\", "
                      "position: {x: 2050, y: 0, z: 2050}, radius: 90}]\n");
  const VirtualFileSystem vfs = maps.mounted();
  const auto night = dwe::assets::loadMapDocument(vfs, "night");
  REQUIRE_MESSAGE(night.has_value(), errorOf(night));
  CHECK(night->id == "night");
  REQUIRE(night->figures.size() == 2);
  CHECK(night->figures[0].id == "crate");
  CHECK(night->figures[1].id == "lamp");
  CHECK(dwe::assets::figuresMapOf(*night) == "day");
  CHECK(dwe::assets::figuresMapOf(*dwe::assets::loadMapDocument(vfs, "day")) == "day");
  CHECK(maps.problem().empty());
}

TEST_CASE("a map with figures_of has none of its own, in its data or a patch") {
  CHECK(errorOf(dwe::assets::parseMapDocument(dayMap() + std::string{OfDay}))
            .contains("no figures of its own"));
  CHECK(errorOf(dwe::assets::parseMapDocument(fixtureMap() + "figures_of: \"Not A Map\"\n"))
            .contains("not a map id"));
  TwoMaps maps{dayMap(), fixtureMap() + std::string{OfDay}};
  maps.memory.addFile("mod/map/night/patch.yaml",
                      "figures_add: [{id: lamp, model: \"figure/lamp\", "
                      "position: {x: 0, y: 0, z: 0}, radius: 90}]\n");
  CHECK(maps.problem().contains("no figures of its own"));
}

TEST_CASE("figures_of names a map of the pack that declares figures") {
  const std::string night = fixtureMap() + std::string{OfDay};
  CHECK(TwoMaps{dayMap(), fixtureMap() + "figures_of: gone\n"}.problem().contains("no data"));
  CHECK(TwoMaps{fixtureMap(), night}.problem().contains("has no figures"));
  CHECK(TwoMaps{fixtureMap() + "figures_of: noon\n", night}.problem().contains("'noon'"));
  CHECK(TwoMaps{dayMap(), fixtureMap() + "figures_of: night\n"}.problem().contains("too"));
  TwoMaps across{dayMap(), night};
  across.memory.addFile("mod/map/day/data.yaml", dayMap());
  CHECK(across.problem().contains("another pack, 'my_mod'"));
}

TEST_CASE("a map whose figures_of does not load has no figures and still loads") {
  const TwoMaps maps{dayMap(), fixtureMap() + "figures_of: gone\n"};
  const auto night = dwe::assets::loadMapDocument(maps.mounted(), "night");
  REQUIRE_MESSAGE(night.has_value(), errorOf(night));
  CHECK(night->figures.empty());
}

TEST_CASE("two maps with the same figures match wherever a figure can go") {
  // The crate stands on row 49 and column 50, and one push takes it ten columns on.
  const auto problemWith = [](std::size_t row, std::size_t column, char cell) {
    return TwoMaps{dayMap(), withCell(fixtureMap() + std::string{OfDay}, row, column, cell)}
        .problem();
  };
  CHECK(problemWith(49, 50, '#').contains("x 50, z 50"));
  CHECK(problemWith(49, 70, '#').contains("x 2050, z 50"));
  CHECK(problemWith(49, 70, 'A').contains("'crate'"));
  CHECK(problemWith(49, 70, 'B').contains("'crate'"));
  // No push takes it there.
  CHECK(problemWith(49, 55, '#').empty());
  CHECK(problemWith(30, 70, '#').empty());
}
