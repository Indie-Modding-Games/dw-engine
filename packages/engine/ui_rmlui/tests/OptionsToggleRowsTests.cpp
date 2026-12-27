#include <InputKeys.hpp>
#include <UiMinimap.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

#include "OptionsMenuFixture.hpp"
#include "ShippedLanguages.hpp"

namespace dwe::ui::optionstest {

TEST_CASE("the options page cycles the shadows and switches the light and the colours") {
  Screen screen{"pause_menu", "es"};
  openOnOptions(screen);
  showTab(screen, "graphics");
  // Before the game publishes them: the defaults, sun shadows and both passes on.
  CHECK(screen.ui->elementText(Menu, "shadows-value") == "Del sol");
  CHECK(screen.ui->elementText(Menu, "enhanced-lighting-value") == "Sí");
  CHECK(screen.ui->elementText(Menu, "vivid-colors-value") == "Sí");
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "shadows", 1);
  adjust(screen, "enhanced-lighting", 1);
  adjust(screen, "vivid-colors", 1);
  const std::vector<UiCommand> commands = screen.ui->takeCommands();
  CHECK(sent(commands, "shadows", UiValue{std::string{"round"}}));
  CHECK(sent(commands, "enhanced_lighting", UiValue{false}));
  CHECK(sent(commands, "vivid_colors", UiValue{false}));
  screen.ui->setSetting("shadows", std::string{"off"});
  CHECK(screen.ui->elementText(Menu, "shadows-value") == "No");
}

TEST_CASE("the options page shows and hides the minimap with either look") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"pause_menu", "es"};
    screen.skin(skin);
    // The old "as the skin decides" reads as shown.
    screen.ui->setSetting("minimap", std::string{"auto"});
    openOnOptions(screen);
    showTab(screen, "interface");
    CHECK_FALSE(screen.ui->elementHasClass(Menu, "show-minimap", "hidden"));
    CHECK(screen.ui->elementText(Menu, "show-minimap-label") == "Mostrar minimapa");
    CHECK(screen.ui->elementText(Menu, "show-minimap-value") == "Sí");
    std::ignore = screen.ui->takeCommands();
    adjust(screen, "show-minimap", 1);
    CHECK(sent(screen.ui->takeCommands(), "minimap", UiValue{std::string{"off"}}));
    // The row shows what the game publishes back.
    screen.ui->setSetting("minimap", std::string{"off"});
    CHECK(screen.ui->elementText(Menu, "show-minimap-value") == "No");
    adjust(screen, "show-minimap", 1);
    CHECK(sent(screen.ui->takeCommands(), "minimap", UiValue{std::string{"on"}}));
  }
}

TEST_CASE("the options page offers the UI addons only when there is one to pick") {
  Screen screen{"pause_menu", "es"};
  screen.ui->setSetting("ui_addons", std::string{"default minimal"});
  screen.ui->setSetting("ui_addon", std::string{"default"});
  screen.ui->setSetting("ui_addon.name.minimal", std::string{"Pausa mínima"});
  openOnOptions(screen);
  showTab(screen, "interface");
  CHECK(screen.ui->elementText(Menu, "ui-addon-label") == "Interfaz");
  CHECK(screen.ui->elementText(Menu, "ui-addon-value") == "La del juego");
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "ui-addon", 1);
  CHECK(sent(screen.ui->takeCommands(), "ui_addon", UiValue{std::string{"minimal"}}));
  screen.ui->setSetting("ui_addon", std::string{"minimal"});
  CHECK(screen.ui->elementText(Menu, "ui-addon-value") == "Pausa mínima");
  adjust(screen, "ui-addon", 1);
  CHECK(sent(screen.ui->takeCommands(), "ui_addon", UiValue{std::string{"default"}}));
  // Safe mode: the game's own only, and the row says why.
  screen.ui->setSetting("ui_addon.safe", true);
  screen.ui->setSetting("ui_addons", std::string{"default"});
  showTab(screen, "game");
  showTab(screen, "interface");
  CHECK(screen.ui->elementText(Menu, "ui-addon-value") == "La del juego (modo seguro)");
  adjust(screen, "ui-addon", 1);
  CHECK_FALSE(sentAny(screen.ui->takeCommands(), "ui_addon"));
}

TEST_CASE("the options page turns the plugins on and off when the packs offer one") {
  Screen screen{"pause_menu", "es"};
  screen.ui->setSetting("ui_plugins.count", 1.0);
  screen.ui->setSetting("ui_plugins", true);
  openOnOptions(screen);
  showTab(screen, "interface");
  CHECK(screen.ui->elementText(Menu, "ui-plugins-label") == "Complementos");
  CHECK(screen.ui->elementText(Menu, "ui-plugins-value") == "Sí");
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "ui-plugins", 1);
  CHECK(sent(screen.ui->takeCommands(), "ui_plugins", UiValue{false}));
}

TEST_CASE("the options page turns the enemies on the minimap on and off, next to the minimap") {
  Screen screen{"pause_menu", "es"};
  openOnOptions(screen);
  showTab(screen, "interface");
  CHECK_FALSE(screen.ui->elementHasClass(Menu, "minimap-enemies", "hidden"));
  CHECK(screen.ui->elementText(Menu, "minimap-enemies-label") == "Enemigos en el minimapa");
  // On until the game says otherwise.
  CHECK(screen.ui->elementText(Menu, "minimap-enemies-value") == "Sí");
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "minimap-enemies", 1);
  CHECK(sent(screen.ui->takeCommands(), "minimap_enemies", UiValue{false}));
  screen.ui->setSetting("minimap_enemies", false);
  CHECK(screen.ui->elementText(Menu, "minimap-enemies-value") == "No");
}

TEST_CASE("the options page turns the items on the minimap on and off, with its description") {
  Screen screen{"pause_menu", "es"};
  openOnOptions(screen);
  showTab(screen, "game");
  CHECK_FALSE(screen.ui->elementHasClass(Menu, "minimap-items", "hidden"));
  CHECK(screen.ui->elementText(Menu, "minimap-items-label") == "Objetos en el minimapa");
  // On until the game says otherwise.
  CHECK(screen.ui->elementText(Menu, "minimap-items-value") == "Sí");
  focusRow(screen, "minimap-items");
  CHECK(screen.ui->elementText(Menu, "option-help").contains("suelo"));
  CHECK(screen.ui->elementText(Menu, "option-tag") == "Mejora");
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "minimap-items", 1);
  CHECK(sent(screen.ui->takeCommands(), "minimap_items", UiValue{false}));
  screen.ui->setSetting("minimap_items", false);
  CHECK(screen.ui->elementText(Menu, "minimap-items-value") == "No");
}

TEST_CASE("the options page turns the need meters and the danger alert on and off, on by default") {
  for (const std::string_view language : {"es", "de"}) {
    CAPTURE(language);
    Screen screen{"pause_menu", language};
    openOnOptions(screen);
    showTab(screen, "interface");
    for (const std::string_view row : {"need-meters", "danger-alert"}) {
      CAPTURE(row);
      CHECK_FALSE(screen.ui->elementHasClass(Menu, row, "hidden"));
      CHECK_FALSE(screen.ui->elementText(Menu, std::string{row} + "-label").empty());
      CHECK(screen.ui->elementText(Menu, std::string{row} + "-value") ==
            (language == "es" ? "Sí" : "Ja"));
      focusRow(screen, row);
      CHECK(screen.ui->elementText(Menu, "option-tag") ==
            (language == "es" ? "Mejora" : "Verbesserung"));
    }
  }
  Screen screen{"pause_menu", "es"};
  openOnOptions(screen);
  showTab(screen, "interface");
  CHECK(screen.ui->elementText(Menu, "need-meters-label") == "Medidores de necesidades");
  CHECK(screen.ui->elementText(Menu, "danger-alert-label") == "Aviso de peligro");
  std::ignore = screen.ui->takeCommands();
  adjust(screen, "need-meters", 1);
  CHECK(sent(screen.ui->takeCommands(), "need_meters", UiValue{false}));
  adjust(screen, "danger-alert", 1);
  CHECK(sent(screen.ui->takeCommands(), "danger_alert", UiValue{false}));
  screen.ui->setSetting("danger_alert", false);
  CHECK(screen.ui->elementText(Menu, "danger-alert-value") == "No");
}

TEST_CASE(
    "the need meters' and the danger alert's descriptions fit their panel in every language") {
  for (const std::string_view language : testlang::ShippedLanguages) {
    for (const std::string_view skin : {"original", "ribbon", "pixel"}) {
      CAPTURE(language);
      CAPTURE(skin);
      Screen screen{"pause_menu", language};
      screen.skin(skin);
      openOnOptions(screen);
      showTab(screen, "interface");
      for (const std::string_view row : {"need-meters", "danger-alert"}) {
        CAPTURE(row);
        focusSettled(screen, row, 2);
        const Ui::Rect panel = rectOf(*screen.ui, "option-info");
        const Ui::Rect text = rectOf(*screen.ui, "option-help");
        CAPTURE(screen.ui->elementText(Menu, "option-help"));
        CHECK(text.bottom <= panel.bottom + 0.5F);
      }
    }
  }
}

TEST_CASE("the rows named after the minimap's options are not the HUD's minimap layers") {
  // The page names its rows after their options: "minimap-items" and "minimap-enemies" are also
  // the ids of the HUD's layers of marks, which the UI fills in every document that has them
  // inside a minimap's disc. A row is no layer: the marks' updates leave its texts alone.
  Screen screen{"pause_menu", "es"};
  openOnOptions(screen);
  const auto hud = assets::AssetId::parse("ui/hud/document");
  REQUIRE(hud.has_value());
  REQUIRE(screen.ui->loadDocument("hud", *hud));
  screen.ui->show("hud");
  screen.ui->setMinimap(fixture::walkableGrid(4, 2), "Playa");
  const MinimapMarker player{.x = 1000.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F};
  const std::array<MinimapMarker, 1> marks{
      MinimapMarker{.x = 600.0F, .z = 100.0F, .facingX = 0.0F, .facingZ = -1.0F}};
  for (const auto& [tab, row] :
       {std::pair{"game", "minimap-items"}, std::pair{"interface", "minimap-enemies"}}) {
    CAPTURE(row);
    showTab(screen, tab);
    // With marks and then none: the HUD's own layers fill and empty.
    screen.ui->setMinimapMarkers(player, std::nullopt, marks, marks);
    screen.frames();
    CHECK(screen.ui->styleProperty("hud", "minimap-item-1", "display") == "block");
    screen.ui->setMinimapMarkers(player, std::nullopt);
    screen.frames();
    CHECK(screen.ui->styleProperty("hud", "minimap-item-1", "display") == "none");
    const std::string label = std::string{row} + "-label";
    CHECK(screen.ui->elementShown(Menu, label));
    CHECK(screen.ui->styleProperty(Menu, label, "display") != "none");
    CHECK_FALSE(screen.ui->elementText(Menu, label).empty());
  }
}

TEST_CASE("the options page steps the music's and the effects' volumes from 0 to 10") {
  for (const std::string_view skin : {"original", "modern"}) {
    CAPTURE(skin);
    Screen screen{"pause_menu", "es"};
    screen.skin(skin);
    openOnOptions(screen);
    showTab(screen, "sound");
    CHECK(screen.ui->elementText(Menu, "music-volume-label") == "Volumen de música");
    CHECK(screen.ui->elementText(Menu, "effects-volume-label") == "Volumen de efectos");
    // The original's level until the game publishes another.
    CHECK(screen.ui->elementText(Menu, "music-volume-value") == "10");
    CHECK(screen.ui->elementText(Menu, "effects-volume-value") == "10");
    // The number has its own cell between the bar and the right arrow, "10" included.
    const auto number = screen.ui->elementRect(Menu, "effects-volume-value");
    const auto bar = screen.ui->elementRect(Menu, "effects-volume-bar");
    const auto more = screen.ui->elementRect(Menu, "effects-volume-more");
    REQUIRE(number.has_value());
    REQUIRE(bar.has_value());
    REQUIRE(more.has_value());
    CHECK(bar.value_or(Ui::Rect{}).right <= number.value_or(Ui::Rect{}).left + 0.5F);
    CHECK(number.value_or(Ui::Rect{}).right <= more.value_or(Ui::Rect{}).left + 0.5F);
    screen.ui->setSetting("music_volume", 7.0);
    CHECK(screen.ui->elementText(Menu, "music-volume-value") == "7");

    std::ignore = screen.ui->takeCommands();
    adjust(screen, "music-volume", -1);
    adjust(screen, "music-volume", 1);
    // Confirming from the highest starts again from silence, so one button reaches every step.
    adjust(screen, "effects-volume", 1);
    std::vector<UiCommand> commands = screen.ui->takeCommands();
    CHECK(sent(commands, "music_volume", UiValue{6.0}));
    CHECK(sent(commands, "music_volume", UiValue{8.0}));
    CHECK(sent(commands, "effects_volume", UiValue{0.0}));

    // Down stops at silence: it never jumps to the loudest.
    screen.ui->setSetting("effects_volume", 0.0);
    CHECK(screen.ui->elementText(Menu, "effects-volume-value") == "0");
    adjust(screen, "effects-volume", -1);
    commands = screen.ui->takeCommands();
    CHECK_FALSE(sentAny(commands, "effects_volume"));
  }
}

TEST_CASE("every skin has the nature volume beside the other two, at seven until chosen") {
  for (const std::string_view skin : {"original", "ribbon", "modern", "pixel", "devvago"}) {
    CAPTURE(skin);
    Screen screen{"pause_menu", "es"};
    screen.skin(skin);
    openOnOptions(screen);
    showTab(screen, "sound");
    CHECK(screen.ui->elementText(Menu, "nature-volume-label") == "Volumen de naturaleza");
    CHECK(screen.ui->elementText(Menu, "nature-volume-value") == "7");
    std::ignore = screen.ui->takeCommands();
    adjust(screen, "nature-volume", -1);
    CHECK(sent(screen.ui->takeCommands(), "nature_volume", UiValue{6.0}));
  }
}

} // namespace dwe::ui::optionstest
