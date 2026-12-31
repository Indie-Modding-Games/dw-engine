#include <CommandId.hpp>
#include <TouchControls.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "GamePackUi.hpp"
#include "coop/hud/CoopHud.hpp"
#include "minimap_setting.hpp"
#include "packages/engine/ui_rmlui/tests/game_pack_fixture.hpp"
#include "touch/HudTapTargets.hpp"

namespace dwe::app {
namespace {

using input::touch::FingerPhase;

constexpr std::string_view CareMenuDocument = "care_menu";

// The disc's drawings a skin needs to be offered.
void addArt(assets::MemoryFileSystem& memory) {
  for (const ui::fixture::ArtStandIn& art : ui::fixture::OriginalArt) {
    memory.addFile(std::filesystem::path{"packs/base"} / art.path,
                   ui::fixture::whitePng(art.width, art.height));
  }
}

// A landscape phone in the field, its touch controls and the HUD of a skin over it.
struct Phone : test::GamePackUi {
  explicit Phone(std::string_view skin) : GamePackUi{"en", &addArt} {
    REQUIRE(ui->setSkin(skin).has_value());
    ui->setSetting("ui_skin", std::string{skin});
    load(HudDocument, "ui/hud/document");
    load(CareMenuDocument, "ui/care_menu/document");
    static_cast<void>(ui->handleEvent(platform::WindowResized{.width = Width, .height = Height}));
    ui->setSetting("hud.shown", true);
    ui->setSetting("hud.care.count", 1.0);
    ui->setSetting("hud.care.0.need", std::string{"low_hp"});
    ui->setSetting("hud.care.0.filter", std::string{"hp"});
    ui->setSetting("hud.care.0.urgent", true);
    ui->setSetting("hud.care.urgent", true);
    ui->setSetting("hud.revision", 1.0);
    ui->show(HudDocument);
    frame();
    frame();
    static_cast<void>(ui->takeCommands());
    controls.layout(Width, Height);
  }

  void frame() {
    ui->tick(state, 1.0 / 60.0);
    ui->update();
  }

  // One frame in which the finger does this; what the platform makes of it is there too.
  void touch(FingerPhase phase, ui::UiInspection::Point point) {
    controls.setScene({.careShown = !ui->capturesInput(),
                       .menuOpen = ui->capturesInput(),
                       .menuActions = {},
                       .screenButtons = ui->capturesInput()
                                            ? std::vector<input::touch::ScreenButton>{}
                                            : touch::hudTapTargets(*ui)});
    std::vector<platform::Event> events;
    controls.handle({.phase = phase, .id = 1, .at = {point.x / Width, point.y / Height}}, events);
    CHECK(events.empty());
    events.emplace_back(platform::MouseMoved{.x = point.x, .y = point.y});
    events.emplace_back(platform::MouseButtonChanged{.button = platform::MouseButton::Left,
                                                     .down = phase == FingerPhase::Down});
    controls.claimPointer(events);
    for (const platform::Event& event : events) {
      static_cast<void>(ui->handleEvent(event));
    }
    frame();
  }

  // Another player in reach, whose tag offers a trade.
  void showTrade() {
    state.handle(platform::GamepadConnected{
        .id = 1, .family = platform::GamepadFamily::Touch, .name = "touch"});
    load(CoopHudDocument, "ui/coop_hud/document");
    ui->setSetting("coop_hud.tag.visible", true);
    ui->setSetting("coop_hud.tag.name", std::string{"Ana"});
    ui->setSetting("coop_hud.tag.x", 50.0);
    ui->setSetting("coop_hud.tag.y", 50.0);
    ui->setSetting("coop_hud.tag.trade", true);
    ui->setSetting("coop_hud.tag.revision", 1.0);
    ui->show(CoopHudDocument);
    frame();
    frame();
    static_cast<void>(ui->takeCommands());
  }

  void tap(std::string_view element, std::string_view document = HudDocument) {
    CAPTURE(element);
    REQUIRE(ui->elementShown(document, element));
    const auto point = ui->elementCenter(document, element);
    REQUIRE(point.has_value());
    touch(FingerPhase::Down, *point);
    CHECK_FALSE(controls.stick().active);
    touch(FingerPhase::Up, *point);
  }

  static constexpr int Width = 2400;
  static constexpr int Height = 1080;
  input::InputState state{input::defaultActionMap()};
  input::touch::TouchControls controls;
};

constexpr std::string_view Looks[] = {"original", "ribbon", "pixel", "devvago"};

} // namespace

TEST_CASE("on a phone a finger on the HUD's menu button opens the menu once, in every skin") {
  for (const std::string_view skin : Looks) {
    CAPTURE(skin);
    Phone phone{skin};
    phone.tap("menu-button");
    CHECK(std::ranges::count(phone.ui->takeCommands(),
                             contract::commandName(contract::CommandId::OpenMenu),
                             &ui::UiCommand::name) == 1);
  }
}

TEST_CASE("on a phone a finger on the care badge opens the care menu, in every skin") {
  for (const std::string_view skin : Looks) {
    CAPTURE(skin);
    Phone phone{skin};
    phone.tap("care-badge");
    CHECK(phone.ui->elementShown(CareMenuDocument, "row-0"));
  }
}

TEST_CASE("on a phone a finger on another player's trade button asks once, in every skin") {
  for (const std::string_view skin : Looks) {
    CAPTURE(skin);
    Phone phone{skin};
    phone.showTrade();
    CHECK(phone.ui->elementText(CoopHudDocument, "tag-trade") == "Trade");
    const auto rect = phone.ui->elementDrawnRect(CoopHudDocument, "tag-trade");
    REQUIRE(rect.has_value());
    CHECK(rect->bottom - rect->top >= 72.0F);
    phone.tap("tag-trade", CoopHudDocument);
    CHECK(std::ranges::count(phone.ui->takeCommands(),
                             contract::commandName(contract::CommandId::CoopTradeAsk),
                             &ui::UiCommand::name) == 1);
    phone.ui->setSetting("coop_hud.tag.trade", false);
    phone.ui->setSetting("coop_hud.tag.revision", 2.0);
    phone.frame();
    CHECK_FALSE(phone.ui->elementShown(CoopHudDocument, "tag-trade"));
  }
}

TEST_CASE("on a phone a finger beside a HUD button is the stick's and presses nothing") {
  for (const std::string_view skin : Looks) {
    for (const std::string_view element : {"menu-button", "care-badge"}) {
      CAPTURE(skin);
      CAPTURE(element);
      Phone phone{skin};
      const auto rect = phone.ui->elementDrawnRect(HudDocument, element);
      REQUIRE(rect.has_value());
      const float away = phone.controls.frame().reach() * 3.0F;
      const ui::UiInspection::Point beside{.x = rect->right + away,
                                           .y = (rect->top + rect->bottom) * 0.5F};
      phone.touch(FingerPhase::Down, beside);
      CHECK(phone.controls.stick().active);
      phone.touch(FingerPhase::Up, beside);
      CHECK_FALSE(phone.controls.stick().active);
      CHECK(phone.ui->takeCommands().empty());
      CHECK_FALSE(phone.ui->capturesInput());
    }
  }
}

TEST_CASE("a hidden HUD has nothing to press") {
  Phone phone{"pixel"};
  CHECK(touch::hudTapTargets(*phone.ui).size() >= 2);
  phone.ui->hide(HudDocument);
  phone.frame();
  CHECK(touch::hudTapTargets(*phone.ui).empty());
}

} // namespace dwe::app
