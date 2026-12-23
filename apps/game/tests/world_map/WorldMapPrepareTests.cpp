#include <TestSupportUiPacks.hpp>

#include <algorithm>
#include <chrono>
#include <thread>

#include "GamePackUi.hpp"
#include "WorldMapFixture.hpp"
#include "world_map.hpp"
#include "world_map/WorldMapAtlas.hpp"
#include "world_map/WorldMapGround.hpp"
#include "world_map/WorldMapPainting.hpp"

using namespace dwe::app;
using namespace dwe::app::test;

namespace {

// Asks until there is an answer, for ten seconds at most.
template <typename Ask>
auto waitFor(Ask ask) {
  auto answer = ask();
  for (int tries = 0; !answer && tries < 1000; ++tries) {
    std::this_thread::sleep_for(std::chrono::milliseconds{10});
    answer = ask();
  }
  return answer;
}

WorldMapLayout twoAreas() {
  return {.width = 100.0F,
          .height = 60.0F,
          .regions = {{.id = "west", .places = {}, .x = 30.0F, .y = 30.0F, .radius = 15.0F},
                      {.id = "east", .places = {}, .x = 70.0F, .y = 30.0F, .radius = 15.0F}},
          .roads = {}};
}

// Stands for the painter, which takes seconds without optimizations.
dwe::assets::Image knownAreasWide(const dwe::ui::WorldMapPicture& picture) {
  const auto known = std::ranges::count(picture.areas, true, &dwe::ui::WorldMapArea::known);
  return {.width = static_cast<std::uint32_t>(known), .height = 1, .pixels = {}};
}

} // namespace

TEST_CASE("the charts are read before the map opens, which finds them there") {
  dwe::assets::MemoryFileSystem memory;
  addGamePack(memory);
  const auto files = mountPacks(memory, {"packs/base", "packs/game", ClassicUiRoot});
  WorldMapAtlas atlas{*files};
  CHECK(atlas.pictures().empty());
  atlas.prepare();
  CHECK(waitFor([&] { return !atlas.pictures().empty(); }));
  CHECK(atlas.pictures().front().image == "world_map/island");
  CHECK(atlas.open([](std::string_view) { return true; }));
  CHECK_FALSE(atlas.chart().places.empty());
}

TEST_CASE("the map opens as well when the charts are still being read") {
  dwe::assets::MemoryFileSystem memory;
  addGamePack(memory);
  const auto files = mountPacks(memory, {"packs/base", "packs/game", ClassicUiRoot});
  WorldMapAtlas atlas{*files};
  atlas.prepare();
  CHECK(atlas.open([](std::string_view) { return true; }));
  CHECK_FALSE(atlas.chart().places.empty());
}

TEST_CASE("a map asks first for the puffs of its mist and for each picture, its sea and clouds") {
  const auto chart = gameChart();
  CHECK(worldMapFirstImages(chart.pictures) ==
        std::vector<std::string>{"world_map/mist", "world_map/island", "world_map/island_sea",
                                 "world_map/island_clouds"});
}

TEST_CASE("the island is painted off the frame, and again only when other areas are known") {
  const WorldMapLayout layout = twoAreas();
  WorldMapPainting painting{&knownAreasWide};
  CHECK_FALSE(painting.poll());
  painting.ask(layout, {true, false});
  const auto first = waitFor([&] { return painting.poll(); });
  REQUIRE(first);
  CHECK(first->width == 1);

  painting.ask(layout, {true, false});
  std::this_thread::sleep_for(std::chrono::milliseconds{50});
  CHECK_FALSE(painting.poll());

  painting.ask(layout, {true, true});
  const auto second = waitFor([&] { return painting.poll(); });
  REQUIRE(second);
  CHECK(second->width == 2);
}

TEST_CASE("what is asked while the island is being painted is painted next") {
  const WorldMapLayout layout = twoAreas();
  WorldMapPainting painting{&knownAreasWide};
  painting.ask(layout, {true, false});
  painting.ask(layout, {true, true});
  const auto first = waitFor([&] { return painting.poll(); });
  const auto second = waitFor([&] { return painting.poll(); });
  REQUIRE(first);
  REQUIRE(second);
  CHECK(first->width == 1);
  CHECK(second->width == 2);
}
