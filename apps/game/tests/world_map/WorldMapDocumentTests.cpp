#include <LogRing.hpp>
#include <Ui.hpp>

#include <format>

#include "../GamePackUi.hpp"
#include "WorldMapFixture.hpp"
#include "world_map.hpp"
#include "world_map/WorldMapMarks.hpp"
#include "world_map/WorldMapSkin.hpp"

using namespace dwe::app;
using namespace dwe::app::test;

namespace {

constexpr std::string_view Document = "world_map";
// The zones' names come with the player's disc: without it the document shows their keys.
constexpr std::string_view NativeForest = "main.map_names.0000";
constexpr std::string_view FileCity = "main.map_names.0043";

// The game's map in the forest over the classic UI's document, in Spanish.
struct ShownMap : GamePackUi {
  ShownMap() : GamePackUi{"es"} { load(Document, "ui/world_map/document"); }

  void publish() {
    auto content = worldMapPanels(map.scene());
    content.append_range(worldMapCard(map.scene()));
    dwe::screens::publish(*ui, content, "world_map.revision");
    dwe::screens::publish(*ui, marks.settings(map.scene()), "world_map.view_revision");
    ui->update();
  }

  void open() {
    dwe::screens::publish(*ui, worldMapNamesToMeasure(map.tour.visit()), "world_map.revision");
    publish();
    ui->show(Document, true);
    // The names' widths come back with the first frame.
    ui->update();
    map.writing = worldMapWritingOf(reported("world_map.names"), map.tour.visit());
    map.tour.search().setNames(map.writing.entries);
    publish();
  }

  [[nodiscard]] std::string reported(std::string_view name) const {
    const dwe::ui::UiValue value = ui->reported(name);
    const auto* text = std::get_if<std::string>(&value);
    return text != nullptr ? *text : std::string{};
  }
  [[nodiscard]] std::string text(std::string_view element) const {
    return ui->elementText(Document, element);
  }
  [[nodiscard]] bool shown(std::string_view element) const {
    return ui->elementShown(Document, element);
  }

  OpenMap map;
  WorldMapMarks marks;
};

} // namespace

TEST_CASE("the map's document tells the game its colours, its names' widths and its panels") {
  ShownMap shown;
  shown.open();
  CHECK(worldMapSkinOf(shown.reported("world_map.look")).has_value());
  CHECK(shown.map.writing.texts.contains("native_forest"));
  CHECK(shown.map.writing.texts.contains("mayo01"));
  CHECK_FALSE(shown.map.writing.texts.contains("beetle_land"));
  for (const std::string_view panel : {"top", "clock", "tools", "levels", "hints"}) {
    CHECK_MESSAGE(shown.reported("world_map.panels").contains(panel), panel);
    const auto rect = shown.ui->elementRect(Document, panel);
    REQUIRE_MESSAGE(rect.has_value(), panel);
    CHECK_MESSAGE(rect->right - rect->left > 20.0F, panel);
    CHECK_MESSAGE(rect->bottom - rect->top < 80.0F, panel);
  }
}

TEST_CASE("the island shows where the player is, and no world where there is one land") {
  ShownMap shown;
  shown.open();
  CHECK(shown.text("crumb-land") == "Isla File");
  CHECK_FALSE(shown.shown("crumb-world"));
  CHECK_FALSE(shown.shown("level-world"));
  CHECK(shown.text("me-name") == NativeForest);
  CHECK(shown.shown("label-0"));
  CHECK_FALSE(shown.shown("label-63"));
  CHECK_FALSE(shown.shown("card"));
}

TEST_CASE("the card and the plate say what is known of a point") {
  ShownMap shown;
  shown.open();
  shown.map.tour.browser().choose("mayo01");
  shown.publish();
  CHECK(shown.shown("card"));
  CHECK(shown.text("card-name") == "Orilla florida");
  CHECK(shown.text("card-note") == NativeForest);
  const std::size_t ways = shown.map.tour.ways().size();
  CHECK(shown.shown(std::format("way-{}", ways - 1)));
  CHECK_FALSE(shown.shown(std::format("way-{}", ways)));
  CHECK_FALSE(shown.shown("act-goal"));

  shown.map.tour.browser().choose("kunemon_bed");
  shown.publish();
  CHECK(shown.text("card-name") == "???");
  CHECK(shown.text("card-about").starts_with("Hay un camino"));
  CHECK_FALSE(shown.shown("services"));

  shown.map.tour.browser().choose("file_city");
  shown.publish();
  CHECK(shown.text("card-name") == FileCity);
  CHECK(shown.text("card-count").contains(" de "));
  CHECK(shown.text("act-goal") == "Poner meta");
  CHECK(shown.shown("service-0"));
}

TEST_CASE("the filters, the search and the way show while they are open") {
  ShownMap shown;
  shown.open();
  CHECK_FALSE(shown.shown("filters"));
  shown.map.tour.use(WorldMapTool::Filters);
  shown.publish();
  CHECK(shown.shown("filters"));
  CHECK(shown.text("filter-name-0") == "Tienda");
  CHECK(shown.text("filter-count-12") == "5");
  shown.map.tour.use(WorldMapTool::Filters);
  shown.map.tour.use(WorldMapTool::Search);
  shown.map.tour.search().write("orilla");
  shown.publish();
  CHECK(shown.shown("search"));
  CHECK(shown.text("search-text") == "orilla");
  CHECK(shown.text("result-name-0") == "Orilla florida");
  CHECK(shown.text("result-zone-0") == NativeForest);
}

TEST_CASE("the document draws the map without a complaint") {
  const auto log = dwe::core::keepLogTail(500);
  ShownMap shown;
  shown.open();
  shown.map.tour.browser().choose("twna");
  shown.publish();
  for (int frame = 0; frame < 5; ++frame) {
    shown.ui->update();
  }
  for (const std::string& line : log->lines()) {
    CHECK_MESSAGE(!line.contains("world_map"), line);
  }
}
