#include <ActionMap.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <PlatformEvents.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <string>
#include <string_view>

#include "SkinSwitchFixture.hpp"

namespace dwe::ui::skintest {

namespace {

// Publishes a small chart as the game does (apps/game/src/player_chart.cpp), its first count
// cells: two Fresh cells, two Ultimate cells and the two the canonical stages call Mega (Phoenixmon
// and HerculesKabuterimon), then four more Fresh cells, two of them past the Fresh box's grid of
// four (one below it, one on a taken place) as a ruleset's could be.
void publishSmallChart(Ui& ui, std::size_t count) {
  struct Cell {
    std::string_view id;
    double x;
    double y;
  };
  constexpr std::array<Cell, 10> Cells{
      Cell{.id = "fr1", .x = 30, .y = 43},   Cell{.id = "fr2", .x = 30, .y = 81},
      Cell{.id = "ul1", .x = 250, .y = 43},  Cell{.id = "houo", .x = 250, .y = 62},
      Cell{.id = "hkab", .x = 274, .y = 43}, Cell{.id = "ul2", .x = 274, .y = 62},
      Cell{.id = "fr3", .x = 30, .y = 119},  Cell{.id = "fr4", .x = 30, .y = 157},
      Cell{.id = "fr5", .x = 30, .y = 195},  Cell{.id = "fr6", .x = 30, .y = 43}};
  for (std::size_t i = 0; i < Cells.size(); ++i) {
    const std::string base = std::format("player.chart.{}.", i);
    ui.setSetting(base + "x", Cells.at(i).x);
    ui.setSetting(base + "y", Cells.at(i).y);
    ui.setSetting(base + "u", 0.0);
    ui.setSetting(base + "v", 0.0);
    ui.setSetting(base + "index", static_cast<double>(i));
    ui.setSetting(base + "id", std::string{Cells.at(i).id});
    ui.setSetting(base + "level", 5.0);
  }
  ui.setSetting("player.chart.count", static_cast<double>(count));
}

// The original skin's pause menu with the chart of publishSmallChart: no canonical stages, no Mega
// step's Megas.
struct ChartPage {
  Content content;
  localization::Catalog texts = catalogIn(mountWithOriginalArt(content), "en");
  std::unique_ptr<Ui> ui = createUi(*content.files, texts);
  input::InputState input{input::defaultActionMap()};

  ChartPage() {
    REQUIRE(ui->skin() == "original");
    loadScreens(*ui);
    ui->setSetting("ui_skin", std::string{"original"});
    ui->setSetting("canonical_stages", false);
    ui->setSetting("player.chart.mega", std::string{});
  }

  void settle() { skintest::settle(*ui, input, 30); }
  void press(platform::KeyCode key) { skintest::press(*ui, input, key); }

  // Opens the pause menu's PLAYER page on its chart tab.
  void open() {
    ui->show("pause_menu", true);
    settle();
    REQUIRE(clickElement(*ui, "pause_menu", "open-player"));
    settle();
    press(input::keys::Right);
    settle();
    REQUIRE(ui->elementHasClass("pause_menu", "player-tab-chart", "selected"));
  }

  [[nodiscard]] std::string focused() const { return ui->focusedElementId("pause_menu"); }
  [[nodiscard]] std::string pagesTop() const {
    return ui->styleProperty("pause_menu", "chart-pages", "top");
  }
  [[nodiscard]] std::string left(int cell) const {
    return ui->styleProperty("pause_menu", std::format("chart-cell-{}", cell), "left");
  }
  [[nodiscard]] std::string top(int cell) const {
    return ui->styleProperty("pause_menu", std::format("chart-cell-{}", cell), "top");
  }
  [[nodiscard]] bool chartHas(std::string_view name) const {
    return ui->elementHasClass("pause_menu", "player-chart", name);
  }
  [[nodiscard]] bool offPage(std::string_view element) const {
    return ui->elementHasClass("pause_menu", element, "off-page");
  }
};

void checkOnePage(ChartPage& chart) {
  // Every cell fits its box: the original's one page, cells where the game puts them, and the Mega
  // box drawn empty beside the Ultimate one (the Champion and Ultimate columns closer).
  CHECK_FALSE(chart.chartHas("chart-paged"));
  CHECK(chart.chartHas("chart-mega"));
  CHECK(chart.ui->elementHasClass("pause_menu", "panel", "chart-wide"));
  CHECK(chart.left(0) == "54dp");
  CHECK(chart.top(0) == "30dp");
  CHECK(chart.left(3) == "687dp");
  CHECK(chart.left(5) == "753dp");
  chart.press(input::keys::Return);
  CHECK(chart.focused() == "chart-cell-0");
  chart.press(input::keys::Down);
  CHECK(chart.focused() == "chart-cell-1");
  chart.press(input::keys::Down);
  chart.settle();
  CHECK(chart.focused() == "chart-cell-1");
  CHECK(chart.pagesTop() == "0dp");
}

void checkCanonicalMegaBox(ChartPage& chart) {
  // The canonical stages: Phoenixmon and HerculesKabuterimon in the Mega box, a sixth box on the
  // same page; the Champion and Ultimate columns closer so the six fit.
  chart.ui->setSetting("canonical_stages", true);
  chart.settle();
  CHECK(chart.chartHas("chart-mega"));
  CHECK_FALSE(chart.chartHas("chart-paged"));
  CHECK(chart.ui->elementHasClass("pause_menu", "panel", "chart-wide"));
  CHECK(chart.left(3) == "855dp");
  CHECK(chart.top(3) == "30dp");
  CHECK(chart.left(4) == "855dp");
  CHECK(chart.top(4) == "87dp");
  CHECK(chart.left(2) == "687dp");
  CHECK(chart.left(5) == "753dp");
  CHECK(chart.top(5) == "87dp");
  CHECK(chart.left(0) == "54dp");
  CHECK_FALSE(chart.offPage("chart-cell-3"));
  // Right from the Fresh column goes through the Ultimate box to the Mega box.
  chart.press(input::keys::Right);
  CHECK(chart.focused() == "chart-cell-2");
  chart.press(input::keys::Right);
  CHECK(chart.focused() == "chart-cell-5");
  chart.press(input::keys::Right);
  CHECK(chart.focused() == "chart-cell-4");
  chart.press(input::keys::Up);
  CHECK(chart.focused() == "chart-cell-3");
  chart.press(input::keys::LeftCtrl);
}

void checkMegaStepBox(ChartPage& chart) {
  // The Mega step's Megas (player.chart.mega) draw the Mega box without the canonical stages.
  chart.ui->setSetting("canonical_stages", false);
  chart.ui->setSetting("player.chart.mega", std::string{"ul2"});
  chart.settle();
  CHECK(chart.chartHas("chart-mega"));
  CHECK(chart.left(5) == "855dp");
  CHECK(chart.top(5) == "30dp");
  CHECK(chart.left(3) == "687dp");
  CHECK(chart.top(3) == "87dp");
  chart.ui->setSetting("player.chart.mega", std::string{});
}

void checkSecondPage(ChartPage& chart) {
  // Six Fresh cells: four on page 1 where the game puts them, the two past the grid on page 2, in
  // the Fresh box's first places; the arrows and the page number under the chart.
  publishSmallChart(*chart.ui, 10);
  chart.settle();
  CHECK(chart.chartHas("chart-paged"));
  CHECK(chart.chartHas("chart-mega"));
  CHECK(chart.top(7) == "372dp");
  CHECK(chart.left(8) == "54dp");
  CHECK(chart.top(8) == "594dp");
  CHECK(chart.top(9) == "708dp");
  CHECK(chart.offPage("chart-cell-8"));
  CHECK(chart.offPage("chart-less"));
  CHECK_FALSE(chart.offPage("chart-more"));
  CHECK(chart.ui->elementText("pause_menu", "chart-page") == "1/2");
}

void checkDownPastColumn(ChartPage& chart) {
  chart.press(input::keys::Return);
  CHECK(chart.focused() == "chart-cell-3");
  chart.press(input::keys::Left);
  chart.press(input::keys::Left);
  CHECK(chart.focused() == "chart-cell-0");
  chart.press(input::keys::Down);
  chart.press(input::keys::Down);
  chart.press(input::keys::Down);
  CHECK(chart.focused() == "chart-cell-7");
  // Down past the column's last cell slides to page 2, onto the column's top cell there; the keys
  // wait for the slide, and page 1's cells are hidden once it ends.
  chart.press(input::keys::Down);
  CHECK(chart.focused() == "chart-cell-8");
  CHECK(chart.pagesTop() != "-564dp");
  CHECK_FALSE(chart.offPage("chart-cell-0"));
  CHECK_FALSE(chart.offPage("chart-stage-other-0"));
  chart.settle();
  CHECK(chart.pagesTop() == "-564dp");
  CHECK(chart.offPage("chart-cell-0"));
  CHECK_FALSE(chart.offPage("chart-cell-8"));
  CHECK(chart.offPage("chart-stage-other-0"));
  CHECK(chart.ui->styleProperty("pause_menu", "chart-stage-0", "top") == "585dp");
  CHECK_FALSE(chart.offPage("chart-less"));
  CHECK(chart.offPage("chart-more"));
  CHECK(chart.ui->elementText("pause_menu", "chart-page") == "2/2");
  chart.press(input::keys::Down);
  CHECK(chart.focused() == "chart-cell-9");
  chart.press(input::keys::Down);
  chart.settle();
  CHECK(chart.focused() == "chart-cell-9");
  CHECK(chart.pagesTop() == "-564dp");
}

void checkUpPastColumn(ChartPage& chart) {
  // Up past the column's first cell goes back to page 1, on the cell it left.
  chart.press(input::keys::Up);
  chart.press(input::keys::Up);
  chart.settle();
  CHECK(chart.pagesTop() == "0dp");
  CHECK(chart.focused() == "chart-cell-7");
  // From a column with nothing on page 2 the cursor goes to the nearest column there, and back.
  chart.press(input::keys::Right);
  CHECK(chart.focused() == "chart-cell-3");
  chart.press(input::keys::Down);
  chart.settle();
  CHECK(chart.pagesTop() == "-564dp");
  CHECK(chart.focused() == "chart-cell-8");
  chart.press(input::keys::Up);
  chart.settle();
  CHECK(chart.focused() == "chart-cell-3");
}

void checkTabTurnsPage(ChartPage& chart) {
  // Out of the cells, Down and Up on the tab turn the page too.
  chart.press(input::keys::LeftCtrl);
  CHECK(chart.focused() == "player-tab-chart");
  chart.press(input::keys::Down);
  chart.settle();
  CHECK(chart.pagesTop() == "-564dp");
  CHECK(chart.focused() == "player-tab-chart");
  chart.press(input::keys::Up);
  chart.settle();
  CHECK(chart.pagesTop() == "0dp");
}

void checkWheelAndArrows(ChartPage& chart) {
  // The wheel over the chart turns it down and back up, and so do the arrows.
  const auto center = chart.ui->elementCenter("pause_menu", "chart-stage-3");
  REQUIRE(center.has_value());
  const Ui::Point point = center.value_or(Ui::Point{});
  static_cast<void>(chart.ui->handleEvent(platform::MouseMoved{.x = point.x, .y = point.y}));
  chart.ui->update();
  static_cast<void>(chart.ui->handleEvent(platform::MouseWheelMoved{.x = 0, .y = -1}));
  chart.settle();
  CHECK(chart.pagesTop() == "-564dp");
  static_cast<void>(chart.ui->handleEvent(platform::MouseWheelMoved{.x = 0, .y = 1}));
  chart.settle();
  CHECK(chart.pagesTop() == "0dp");
  REQUIRE(clickElement(*chart.ui, "pause_menu", "chart-more"));
  chart.settle();
  CHECK(chart.pagesTop() == "-564dp");
  REQUIRE(clickElement(*chart.ui, "pause_menu", "chart-less"));
  chart.settle();
  CHECK(chart.pagesTop() == "0dp");
}

void checkMegaBoxWithSecondPage(ChartPage& chart) {
  // The Mega box and a page 2 at once: six boxes on both pages.
  chart.ui->setSetting("canonical_stages", true);
  chart.settle();
  CHECK(chart.chartHas("chart-mega"));
  CHECK(chart.chartHas("chart-paged"));
  CHECK(chart.left(3) == "855dp");
  CHECK(chart.top(8) == "594dp");
}

void checkBackToOnePage(ChartPage& chart) {
  // Back to the original's cells: one page, the Mega box empty.
  chart.ui->setSetting("canonical_stages", false);
  publishSmallChart(*chart.ui, 6);
  chart.settle();
  CHECK_FALSE(chart.chartHas("chart-paged"));
  CHECK(chart.chartHas("chart-mega"));
  CHECK_FALSE(chart.offPage("chart-cell-3"));
  CHECK(chart.left(3) == "687dp");
  CHECK(chart.pagesTop() == "0dp");
}

} // namespace

// The chart's pages and Mega box (apps/docs/modules/apps/game.md, «Canonical stages»): the
// original's one page while every box's cells fit its grid; the Mega box always a sixth box on the
// same page (with the canonical stages' or the Mega step's Megas, or empty); and the cells past a
// box's grid on a next page with the same boxes, reached with Down past a column's last cell, Down
// on the tab, the wheel or the arrow, and left with Up, the cursor in its column.
TEST_CASE("the original skin's chart draws the Mega box and pages past a full box") {
  ChartPage chart;
  publishSmallChart(*chart.ui, 6);
  chart.open();
  checkOnePage(chart);
  checkCanonicalMegaBox(chart);
  checkMegaStepBox(chart);
  checkSecondPage(chart);
  checkDownPastColumn(chart);
  checkUpPastColumn(chart);
  checkTabTurnsPage(chart);
  checkWheelAndArrows(chart);
  checkMegaBoxWithSecondPage(chart);
  checkBackToOnePage(chart);
}

// The partner on the chart (player.chart.partner): its cell drawn even when not raised yet and the
// chart opened on it, on its page; a partner the chart has no cell for is named under it.
TEST_CASE("the original skin's chart opens on the partner and names one it has no cell for") {
  ChartPage chart;
  chart.ui->setSetting("player.chart.raised", std::string{});
  publishSmallChart(*chart.ui, 10);
  chart.ui->setSetting("player.chart.8.source", std::string{"texture/etcdat/sboy?palette=0"});
  chart.ui->setSetting("player.chart.partner", 8.0);
  chart.ui->setSetting("player.chart.partner_name", std::string{"Fresh five"});
  const auto hidden = [&chart](std::string_view element) {
    return chart.ui->elementHasClass("pause_menu", element, "hidden");
  };

  chart.open();
  CHECK(chart.ui->elementText("pause_menu", "chart-page") == "2/2");
  CHECK_FALSE(hidden("chart-icon-8"));
  CHECK(hidden("chart-icon-7"));
  CHECK(hidden("chart-partner-note"));
  chart.press(input::keys::Return);
  CHECK(chart.ui->focusedElementId("pause_menu") == "chart-cell-8");
  chart.press(input::keys::LeftCtrl);

  chart.ui->setSetting("player.chart.partner", 42.0);
  chart.settle();
  CHECK_FALSE(hidden("chart-partner-note"));
  CHECK(chart.ui->elementText("pause_menu", "chart-partner-note") ==
        "Fresh five has no place in this chart.");
  CHECK(chart.ui->elementHasClass("pause_menu", "player-chart", "partner-outside"));
  CHECK(hidden("chart-icon-8"));

  chart.ui->setSetting("player.chart.partner", -1.0);
  chart.settle();
  CHECK(hidden("chart-partner-note"));
  CHECK_FALSE(chart.ui->elementHasClass("pause_menu", "player-chart", "partner-outside"));
}

} // namespace dwe::ui::skintest
