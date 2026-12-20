#include <BagView.hpp>
#include <PlayerToolsView.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "packages/game/inventory/tests/fixture.hpp"

using namespace dwe::game::inventory;
using namespace dwe::game::inventory::testing;

namespace {

dwe::ui::UiValue valueOf(const dwe::screens::ScreenSettings& settings, std::string_view name) {
  const auto found = std::ranges::find(settings, name, &dwe::screens::ScreenSetting::name);
  REQUIRE(found != settings.end());
  return found->value;
}

} // namespace

TEST_CASE("the player page's tool slots publish the sprite, the item's icon and the gauge") {
  ToolRules rules;
  ToolRule rod;
  rod.id = "rod";
  rod.trigger = 45;
  rod.sprite = "player-item-0";
  ToolRule kit;
  kit.id = "kit";
  kit.item = std::string{Tonic};
  kit.gauge = "bag";
  ToolRule spare;
  spare.id = "spare";
  spare.item = std::string{Bun};
  spare.icon = std::string{GateKey};
  rules.tools = {rod, kit, spare};
  const std::vector<ToolSlot> slots{{.rule = &rules.tools[0], .owned = true},
                                    {.rule = &rules.tools[1], .owned = true},
                                    {.rule = &rules.tools[2], .owned = false}};
  const dwe::screens::ToolGaugeOf gauges =
      [](std::string_view gauge) -> std::optional<dwe::screens::ToolGauge> {
    if (gauge != "bag") {
      return std::nullopt;
    }
    return dwe::screens::ToolGauge{.filled = 5, .capacity = 5};
  };

  const auto settings = dwe::screens::playerToolSettings(
      slots, dwe::game::inventory::testing::fixtureItems(), gauges);
  CHECK(valueOf(settings, "player.tool.count") == dwe::ui::UiValue{3.0});
  CHECK(valueOf(settings, "player.tool.0.sprite") ==
        dwe::ui::UiValue{std::string{"player-item-0"}});
  CHECK(valueOf(settings, "player.tool.0.gauge") == dwe::ui::UiValue{std::string{}});
  CHECK(valueOf(settings, "player.tool.1.icon") ==
        dwe::ui::UiValue{std::string{"/texture/etcdat/item?palette=3"}});
  CHECK(valueOf(settings, "player.tool.1.gauge") == dwe::ui::UiValue{std::string{"5/5"}});
  CHECK(valueOf(settings, "player.tool.1.gauge_full") == dwe::ui::UiValue{true});
  CHECK(valueOf(settings, "player.tool.2.owned") == dwe::ui::UiValue{false});
  CHECK(valueOf(settings, "player.tool.2.icon_rect") ==
        dwe::ui::UiValue{std::string{"176 112 16 16"}});
}

TEST_CASE("an item with a picture of its pack shows that picture whole in the menus") {
  dwe::assets::ItemEntry kit;
  kit.id = "kit";
  kit.iconPalette = 3;
  kit.iconImage = "/ui/items/kit.png";
  const auto icon = dwe::screens::itemIconOf(kit);
  REQUIRE(icon.has_value());
  CHECK(icon->image == "/ui/items/kit.png");
  CHECK(icon->rect == "0 0 16 16");
}
