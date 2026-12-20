#include <PlatformEvents.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "pause_menu_ui.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view ToolsMenu = "pause_menu";

void publishTools(ui::Ui& ui, int count) {
  ui.setSetting("player.tool.count", static_cast<double>(count));
  for (int index = 0; index < count; ++index) {
    const std::string base = "player.tool." + std::to_string(index) + ".";
    ui.setSetting(base + "id", "tool_" + std::to_string(index));
    ui.setSetting(base + "owned", true);
    ui.setSetting(base + "sprite", std::string{});
    ui.setSetting(base + "icon", std::string{"/texture/etcdat/item?palette=3"});
    ui.setSetting(base + "icon_rect", std::string{"0 0 16 16"});
    ui.setSetting(base + "gauge", std::string{index == 2 ? "3/5" : ""});
    ui.setSetting(base + "gauge_full", false);
  }
}

void click(test::MenuUi& menu, std::string_view element) {
  const auto point = menu.ui->elementCenter(ToolsMenu, element);
  REQUIRE(point.has_value());
  static_cast<void>(menu.ui->handleEvent(platform::MouseMoved{.x = point->x, .y = point->y}));
  static_cast<void>(menu.ui->handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = true}));
  static_cast<void>(menu.ui->handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = false}));
  menu.ui->update();
}

void openPlayerPage(test::MenuUi& menu) {
  menu.ui->show(ToolsMenu, true);
  menu.ui->update();
  click(menu, "open-player");
}

} // namespace

TEST_CASE("four tools or fewer fill one page of slots without arrows") {
  test::MenuUi menu;
  publishTools(*menu.ui, 3);
  openPlayerPage(menu);
  CHECK_FALSE(menu.ui->elementHasClass(ToolsMenu, "player-tool-mini-2", "hidden"));
  CHECK(menu.ui->elementHasClass(ToolsMenu, "player-tool-mini-3", "hidden"));
  CHECK(menu.ui->elementText(ToolsMenu, "player-tool-mini-gauge-2") == "3/5");
  CHECK_FALSE(menu.ui->elementShown(ToolsMenu, "player-tools-mini-next"));
  CHECK_FALSE(menu.ui->elementShown(ToolsMenu, "player-tools-mini-prev"));
  CHECK(menu.ui->elementHasClass(ToolsMenu, "player-tools-page", "hidden"));
}

TEST_CASE("more than four tools page by four, the arrows clicked stop at either end") {
  test::MenuUi menu;
  publishTools(*menu.ui, 6);
  openPlayerPage(menu);
  REQUIRE(menu.ui->elementShown(ToolsMenu, "player-tools-mini-next"));
  CHECK(menu.ui->elementText(ToolsMenu, "player-tools-mini-page") == "1/2");
  CHECK(menu.ui->elementHasClass(ToolsMenu, "player-tools-mini-prev", "unavailable"));
  click(menu, "player-tools-mini-prev");
  CHECK(menu.ui->elementText(ToolsMenu, "player-tools-mini-page") == "1/2");
  click(menu, "player-tools-mini-next");
  CHECK(menu.ui->elementText(ToolsMenu, "player-tools-page") == "2/2");
  CHECK_FALSE(menu.ui->elementHasClass(ToolsMenu, "player-tool-mini-1", "hidden"));
  CHECK(menu.ui->elementHasClass(ToolsMenu, "player-tool-mini-2", "hidden"));
  CHECK(menu.ui->elementHasClass(ToolsMenu, "player-tools-mini-next", "unavailable"));
  click(menu, "player-tools-mini-next");
  CHECK(menu.ui->elementText(ToolsMenu, "player-tools-mini-page") == "2/2");
  publishTools(*menu.ui, 4);
  menu.ui->update();
  CHECK_FALSE(menu.ui->elementShown(ToolsMenu, "player-tools-mini-next"));
  CHECK_FALSE(menu.ui->elementHasClass(ToolsMenu, "player-tool-mini-0", "hidden"));
}

} // namespace dwe::app
