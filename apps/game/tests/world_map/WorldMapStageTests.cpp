#include <InputKeys.hpp>

#include "GamePackUi.hpp"
#include "WorldMapFixture.hpp"
#include "world_map/WorldMapStage.hpp"

using namespace dwe::app;
using namespace dwe::app::test;
using dwe::game::world_chart::Level;
using dwe::platform::KeyChanged;

namespace {

struct Stage {
  dwe::assets::MemoryFileSystem memory;
  std::unique_ptr<dwe::assets::VirtualFileSystem> files;
  std::unique_ptr<dwe::localization::Catalog> texts;
  std::unique_ptr<dwe::ui::Ui> ui;
  std::unique_ptr<WorldMapStage> stage;
  std::set<std::string, std::less<>> visited{"twna01", "mayo00"};

  Stage() {
    addGamePack(memory);
    files = mountPacks(memory, {"packs/base", "packs/game", ClassicUiRoot});
    texts = loadTexts(*files, "en");
    ui = createUi(files.get(), texts.get());
    stage = std::make_unique<WorldMapStage>(*ui, *files);
  }

  bool open(std::string_view map, std::span<const std::string> doors = {}) {
    return stage->open({.visited = visited,
                        .partner = "agumon",
                        .plays = [](std::string_view) { return true; },
                        .mapId = map,
                        .doors = doors});
  }
};

} // namespace

TEST_CASE("the map opens where the player is, or by the first door it knows") {
  Stage map;
  REQUIRE(map.open("mayo01"));
  CHECK(map.stage->tour()->visit().known.here == "mayo01");
  const std::vector<std::string> doors{"pack:hall", "twna01"};
  REQUIRE(map.open("pack:room", doors));
  CHECK(map.stage->tour()->visit().known.here == "twna");
  REQUIRE(map.open("pack:room"));
  CHECK(map.stage->tour()->visit().known.here.empty());
  map.stage->close();
  CHECK(map.stage->tour() == nullptr);
  CHECK(map.stage->press("cancel") == WorldMapAnswer::Leave);
}

TEST_CASE("a finger's close button leaves the map from anywhere, cancel one step at a time") {
  Stage map;
  REQUIRE(map.open("mayo01"));
  map.stage->use(WorldMapTool::Search);
  CHECK(map.stage->press("cancel") == WorldMapAnswer::Stay);
  map.stage->use(WorldMapTool::Search);
  CHECK(map.stage->press("menu") == WorldMapAnswer::Leave);
}

TEST_CASE("Android's back button closes the search, then the zone, then the map") {
  Stage map;
  REQUIRE(map.open("mayo01"));
  WorldMapTour& tour = *map.stage->tour();
  tour.browser().enterLevel(Level::Zone);
  tour.browser().camera().update(10.0F);
  REQUIRE(tour.browser().view().level() == Level::Zone);

  map.stage->use(WorldMapTool::Search);
  CHECK(map.stage->handle(
      KeyChanged{.key = dwe::input::keys::SystemBack, .down = true, .repeat = false}));
  CHECK_FALSE(tour.panels().search.isOpen());

  CHECK(map.stage->press("cancel") == WorldMapAnswer::Stay);
  tour.browser().camera().update(10.0F);
  CHECK(tour.browser().view().level() == Level::Island);
  CHECK(map.stage->press("cancel") == WorldMapAnswer::Leave);
}

TEST_CASE("confirm goes to the player picked on the map, when he can be reached") {
  Stage map;
  map.stage->setFriends({{.label = {}, .mapId = "twna01", .id = 2, .canGo = true},
                         {.label = {}, .mapId = "mayo00", .id = 3}});
  REQUIRE(map.open("mayo01"));
  CHECK(map.stage->press("confirm") == WorldMapAnswer::Stay);
  map.stage->use(WorldMapTool::Friend);
  CHECK(map.stage->tour()->browser().selection().chosen == "twna");
  CHECK(map.stage->press("confirm") == WorldMapAnswer::GoToFriend);
  map.stage->use(WorldMapTool::Friend);
  CHECK(map.stage->press("confirm") == WorldMapAnswer::Stay);
}

TEST_CASE("the search keeps the keyboard while it is open") {
  Stage map;
  REQUIRE(map.open("mayo01"));
  const KeyChanged key{.key = dwe::input::keys::M, .down = true, .repeat = false};
  CHECK_FALSE(map.stage->handle(key));
  map.stage->use(WorldMapTool::Search);
  CHECK(map.stage->handle(key));
  CHECK(map.stage->handle(
      KeyChanged{.key = dwe::input::keys::Escape, .down = true, .repeat = false}));
  CHECK_FALSE(map.stage->tour()->panels().search.isOpen());
}
