#include <ActionMap.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <format>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "SkinSwitchFixture.hpp"

namespace dwe::ui::skintest {

namespace {

// A technique in the Techset's first slot and the finisher's (the fifth, shown on the Final row),
// and one to pick with a long name.
void publishTechniques(Ui& ui) {
  for (const int slot : {0, 4}) {
    const std::string base = std::format("partner.technique.{}.", slot);
    ui.setSetting(base + "empty", false);
    ui.setSetting(base + "name", std::string{"Spit Fire"});
    ui.setSetting(base + "range", 3.0);
  }
  ui.setSetting("partner.technique.choice.0.available", true);
  ui.setSetting("partner.technique.choice.0.known", true);
  ui.setSetting("partner.technique.choice.0.equipped", true);
  ui.setSetting("partner.technique.choice.0.slot", 0.0);
  ui.setSetting("partner.technique.choice.0.name", std::string{"Spit Fire of a Very Long Name"});
  ui.setSetting("partner.technique.choice.0.power", 66.0);
  ui.setSetting("partner.technique.choice.0.mp", 12.0);
  ui.setSetting("partner.technique.choice.0.range", 3.0);
  ui.setSetting("partner.technique.choice.0.effect", 1.0);
  ui.setSetting("partner.technique.can_finish", true);
}

void checkTechInfoWindow(const Ui& ui) {
  // The focused technique's window, on the right for the grid's first column: its name on a plate
  // as wide as the card below it, the values one under another inside the card. A name too long for
  // the plate is squeezed into it on one line.
  CHECK(ui.elementHasClass("partner_menu", "tech-info", "info-right"));
  CHECK(ui.elementText("partner_menu", "tech-info-name-text") == "Spit Fire of a Very Long Name");
  const auto name = ui.elementRect("partner_menu", "tech-info-name");
  const auto stats = ui.elementRect("partner_menu", "tech-info-stats");
  REQUIRE(name.has_value());
  REQUIRE(stats.has_value());
  CHECK(name->top == doctest::Approx(stats->top).epsilon(0.01));
  CHECK(name->left == doctest::Approx(stats->left).epsilon(0.01));
  CHECK(name->right == doctest::Approx(stats->right).epsilon(0.01));
  float above = name->bottom;
  for (const char* row : {"power", "mp", "range", "effect"}) {
    CAPTURE(row);
    const auto value = ui.elementRect("partner_menu", std::string{"tech-info-"} + row);
    REQUIRE(value.has_value());
    CHECK_FALSE(ui.elementText("partner_menu", std::string{"tech-info-"} + row).empty());
    CHECK(value->top >= above);
    CHECK(value->left > stats->left);
    CHECK(value->right <= stats->right);
    above = value->bottom;
  }
  CHECK(above <= stats->bottom);
  CHECK(ui.styleProperty("partner_menu", "tech-info-name-text", "transform").find("scale") !=
        std::string::npos);
  const auto drawn = ui.elementDrawnRect("partner_menu", "tech-info-name-text");
  REQUIRE(drawn.has_value());
  CHECK(drawn->right <= name->right);
  CHECK(drawn->bottom - drawn->top < 50.0F);
}

} // namespace

TEST_CASE(
    "the original skin's Tech page: no Final range, the help page on the extra action, out on cancel") {
  // game_menu.c: tickDigimonMenu and renderDigimonMovesView (MENU_STATE 6 to 9).
  Content content;
  addOriginalArt(content);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->skin() == "original");
  REQUIRE(ui->loadDocument("partner_menu", idOf("ui/partner_menu/document")));
  // The game's mirror of the skin for the scripts (apps/game/src/ui_skin_setting.cpp).
  ui->setSetting("ui_skin", std::string{"original"});
  publishTechniques(*ui);
  input::InputState input{input::defaultActionMap()};
  ui->show("partner_menu", true);
  const auto settle = [&] { skintest::settle(*ui, input, 60); };
  settle();

  // The status page names SPEED and BRAINS with the small-caps pictures beside their icons.
  CHECK(
      ui->styleProperty("partner_menu", "stat-2-label", "decorator").contains("status-speed-name"));
  CHECK(ui->styleProperty("partner_menu", "stat-3-label", "decorator")
            .contains("status-brains-name"));

  press(*ui, input, input::keys::Right);
  settle();
  // The Techset row names its range; the Final row never does.
  CHECK_FALSE(ui->elementText("partner_menu", "tech-range-0").empty());
  CHECK(ui->elementText("partner_menu", "tech-range-3").empty());
  CHECK(ui->elementText("partner_menu", "tech-name-text-3") == "Spit Fire");

  press(*ui, input, input::keys::Return);
  settle();
  REQUIRE(ui->elementHasClass("partner_menu", "scrim", "tech-editing"));
  static_cast<void>(ui->takeCues());

  checkTechInfoWindow(*ui);

  // The game counts the extra action's presses in a setting; one opens the help page, with a sound.
  ui->setSetting("partner_menu.extra_presses", 1.0);
  ui->update();
  CHECK(ui->elementHasClass("partner_menu", "scrim", "tech-help"));
  const std::vector<UiCue> cues = ui->takeCues();
  CHECK(std::ranges::find(cues, UiCue::Confirm) != cues.end());
  CHECK_FALSE(ui->elementText("partner_menu", "tech-help-cancel-key").empty());

  // On the help page only cancel works, back to the change view.
  press(*ui, input, input::keys::Down);
  CHECK(ui->elementHasClass("partner_menu", "scrim", "tech-help"));
  press(*ui, input, input::keys::LeftCtrl);
  CHECK_FALSE(ui->elementHasClass("partner_menu", "scrim", "tech-help"));
  CHECK(ui->elementHasClass("partner_menu", "scrim", "tech-editing"));

  // Out of the change view the extra action does nothing.
  press(*ui, input, input::keys::LeftCtrl);
  settle();
  REQUIRE_FALSE(ui->elementHasClass("partner_menu", "scrim", "tech-editing"));
  ui->setSetting("partner_menu.extra_presses", 2.0);
  ui->update();
  CHECK_FALSE(ui->elementHasClass("partner_menu", "scrim", "tech-help"));
}

// The portraits of the player and the partner reach past their clips over the tabs; a click on a
// tab must land on it.
TEST_CASE("the original skin's player and partner pages switch tabs on a click") {
  Content content;
  addOriginalArt(content);
  const SkinnedUi skinned{content, "es"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->skin() == "original");
  loadScreens(*ui);
  ui->setSetting("ui_skin", std::string{"original"});
  input::InputState input{input::defaultActionMap()};
  const auto settle = [&] { skintest::settle(*ui, input, 60); };

  // The pause menu's PLAYER page: each of its five tabs, clicked.
  ui->show("pause_menu", true);
  settle();
  CHECK(clickElement(*ui, "pause_menu", "open-player"));
  settle();
  REQUIRE(ui->elementHasClass("pause_menu", "player-tab-player", "selected"));
  for (const std::string_view tab : {"chart", "medals", "card", "city", "player"}) {
    CAPTURE(tab);
    const std::string id = std::format("player-tab-{}", tab);
    static_cast<void>(clickElement(*ui, "pause_menu", id));
    settle();
    CHECK(ui->elementHasClass("pause_menu", id, "selected"));
  }
  ui->hide("pause_menu");

  // The partner's page: Status and Tech.
  ui->show("partner_menu", true);
  settle();
  REQUIRE(ui->elementHasClass("partner_menu", "tab-status", "selected"));
  static_cast<void>(clickElement(*ui, "partner_menu", "tab-tech"));
  settle();
  CHECK(ui->elementHasClass("partner_menu", "tab-tech", "selected"));
  static_cast<void>(clickElement(*ui, "partner_menu", "tab-status"));
  settle();
  CHECK(ui->elementHasClass("partner_menu", "tab-status", "selected"));
}

TEST_CASE("the modern skin's partner tabs switch the page on left and right, as the original's") {
  Content content;
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->skin() == "modern");
  REQUIRE(ui->loadDocument("partner_menu", idOf("ui/partner_menu/document")));
  ui->setSetting("ui_skin", std::string{"modern"});
  input::InputState input{input::defaultActionMap()};
  ui->show("partner_menu", true);
  frame(*ui, input);
  REQUIRE(ui->focusedElementId("partner_menu") == "tab-status");

  // Right through every page, the focus staying on the tabs, then on to Back.
  for (const std::string_view page : {"tech", "items", "care"}) {
    CAPTURE(page);
    press(*ui, input, input::keys::Right);
    const std::string tab = std::format("tab-{}", page);
    CHECK(ui->focusedElementId("partner_menu") == tab);
    CHECK(ui->elementHasClass("partner_menu", tab, "selected"));
    CHECK_FALSE(ui->elementHasClass("partner_menu", std::format("page-{}", page), "hidden"));
  }
  press(*ui, input, input::keys::Right);
  CHECK(ui->focusedElementId("partner_menu") == "close");
  CHECK(ui->elementHasClass("partner_menu", "tab-care", "selected"));
  // Left from Back opens the last page again, and on back to the first.
  press(*ui, input, input::keys::Left);
  CHECK(ui->elementHasClass("partner_menu", "tab-care", "selected"));
  for (int step = 0; step < 3; ++step) {
    press(*ui, input, input::keys::Left);
  }
  CHECK(ui->focusedElementId("partner_menu") == "tab-status");
  CHECK(ui->elementHasClass("partner_menu", "tab-status", "selected"));
  CHECK(ui->elementHasClass("partner_menu", "page-tech", "hidden"));
}

TEST_CASE("the modern skin's partner age says day for one and days for any other count") {
  Content content;
  const assets::VirtualFileSystem& files = content.mount();
  for (const auto& [language, one, two] :
       {std::tuple{"en", "1 day", "2 days"}, std::tuple{"es", "1 día", "2 días"}}) {
    CAPTURE(language);
    const localization::Catalog texts = catalogIn(files, language);
    auto ui = createUi(files, texts);
    REQUIRE(ui->loadDocument("partner_menu", idOf("ui/partner_menu/document")));
    ui->setSetting("ui_skin", std::string{"modern"});
    ui->show("partner_menu", true);
    double revision = 0.0;
    const auto age = [&](double days) {
      ui->setSetting("partner.age", days);
      revision += 1.0;
      ui->setSetting("partner.revision", revision);
      ui->update();
      return ui->elementText("partner_menu", "status-age-text");
    };
    CHECK(age(1.0) == one);
    CHECK(age(2.0) == two);
  }
}

} // namespace dwe::ui::skintest
