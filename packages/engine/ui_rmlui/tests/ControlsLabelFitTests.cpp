#include <ControlName.hpp>
#include <ControlRebinding.hpp>
#include <RebindableActions.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <format>
#include <set>
#include <string>
#include <string_view>

#include "LabelFitFixture.hpp"

// The controls page and the care menu in every skin and language: nothing leaves its box.

namespace dwe::ui::labelfit {
namespace {

// The looks the player can pick.
constexpr std::array<std::string_view, 4> Looks{"original", "ribbon", "pixel", "devvago"};

constexpr std::string_view Page = "controls";
constexpr std::string_view CareMenu = "care_menu";

// Every action changed, so each row shows its reset.
void publishControls(Ui& ui) {
  const input::ActionMap map = input::defaultActionMap();
  std::string rows;
  for (const input::ActionUse& use : input::actionUses()) {
    if (use.group.empty()) {
      continue;
    }
    rows += std::format("{}{}/{}", rows.empty() ? "" : " ", use.group, use.action);
    for (const input::ControlSide side :
         {input::ControlSide::KeyboardMouse, input::ControlSide::Gamepad}) {
      std::string controls;
      for (const input::Binding& control : input::bindingsOf(map, use.action, side)) {
        controls += (controls.empty() ? "" : " ") + input::controlName(control);
      }
      ui.setSetting(std::format("controls.{}.{}",
                                side == input::ControlSide::Gamepad ? "gamepad" : "keyboard",
                                use.action),
                    controls);
    }
    ui.setSetting(std::format("controls.changed.{}", use.action), true);
  }
  ui.setSetting("controls.any_changed", true);
  ui.setSetting("controls.actions", rows);
}

void publishNotice(Ui& ui, std::string_view waits, std::string_view taken, bool swap) {
  ui.setSetting("controls.capture_side", std::string{waits.empty() ? "" : "gamepad"});
  ui.setSetting("controls.capture_seconds", 8.0);
  ui.setSetting("controls.can_swap", swap);
  ui.setSetting("controls.taken_by", std::string{taken.empty() ? "" : "map_search map_friend"});
  ui.setSetting("controls.taken", std::string{taken});
  ui.setSetting("controls.capture", std::string{waits});
}

std::size_t groupCount() {
  std::set<std::string_view> groups;
  for (const input::ActionUse& use : input::actionUses()) {
    if (!use.group.empty()) {
      groups.insert(use.group);
    }
  }
  return groups.size();
}

} // namespace

TEST_CASE("the controls page stays inside its boxes in every group, skin and language") {
  for (const std::string_view language : Languages) {
    CAPTURE(language);
    const auto screen = screenIn(Page, language);
    Ui& ui = *screen->ui;
    publishControls(ui);
    for (const std::string_view skin : Looks) {
      CAPTURE(skin);
      screen->skin(skin);
      publishNotice(ui, "", "", false);
      ui.show(Page, true);
      screen->frames(6);
      for (std::size_t group = 0; group < groupCount(); ++group) {
        CAPTURE(group);
        CHECK(overflowsOf(ui, Page).empty());
        screen->press(input::keys::E);
        screen->frames(4);
      }
      publishNotice(ui, "battle_stance_aggressive", "", false);
      screen->frames(4);
      CHECK(overflowsOf(ui, Page).empty());
      for (const bool swap : {false, true}) {
        publishNotice(ui, "", "gamepad:right_shoulder", swap);
        screen->frames(4);
        CHECK(overflowsOf(ui, Page).empty());
      }
      ui.hide(Page);
      screen->frames(1);
    }
  }
}

TEST_CASE("the care menu's toilet row stays inside its box in every skin and language") {
  for (const std::string_view language : Languages) {
    CAPTURE(language);
    const auto screen = screenIn(CareMenu, language);
    Ui& ui = *screen->ui;
    ui.setSetting("hud.care.count", 1.0);
    ui.setSetting("hud.care.0.need", std::string{"toilet"});
    ui.setSetting("hud.care.0.filter", std::string{});
    ui.setSetting("hud.care.0.urgent", true);
    ui.setSetting("hud.care.0.slot", 3.0);
    ui.setSetting("hud.care.0.item", std::string{"WWWWWWWWWWWW WWWWW"});
    ui.setSetting("hud.care.0.item_count", 99.0);
    for (const std::string_view skin : Looks) {
      CAPTURE(skin);
      screen->skin(skin);
      for (const std::string_view result : {"", "partner_menu.bag_result.refused"}) {
        CAPTURE(result);
        ui.setSetting("bag.result_item", std::string{"WWWWWWWWWWWW WWWWW"});
        ui.show(CareMenu, true);
        ui.setSetting("bag.result", std::string{result});
        screen->frames(6);
        CHECK(overflowsOf(ui, CareMenu).empty());
        ui.setSetting("bag.result", std::string{});
        ui.hide(CareMenu);
        screen->frames(1);
      }
    }
  }
}

} // namespace dwe::ui::labelfit
