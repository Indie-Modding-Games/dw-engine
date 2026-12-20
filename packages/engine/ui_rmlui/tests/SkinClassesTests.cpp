#include <LocalizationCatalog.hpp>
#include <RmlUiBackend.hpp>
#include <SkinCatalog.hpp>
#include <Ui.hpp>
#include <UiSkin.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

#include "SkinSwitchFixture.hpp"

namespace dwe::ui::skintest {

// A skin of the tests' pack that marks elements of the shared HUD document, one of them an id the
// HUD lacks.
constexpr std::string_view ClassySkin = "id: classy\nname: ui_skin.classy\nextends: modern\n"
                                        "document_classes:\n"
                                        "  hud:\n"
                                        "    field-meter-0-bar: [pips, wide]\n"
                                        "    field-pool-1-bar: [pips]\n"
                                        "    no-such-element: [pips]\n"
                                        "layout:\n"
                                        "  hud: {bars: pips}\n";

TEST_CASE("a skin's document classes go on when a document loads and come off on a switch") {
  Content content;
  content.add("ui/skins/classy/skin.yaml", ClassySkin);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->setSkin("classy"));
  const WarningCapture warnings;
  loadScreens(*ui);
  CHECK(ui->elementHasClass("hud", "field-meter-0-bar", "pips"));
  CHECK(ui->elementHasClass("hud", "field-meter-0-bar", "wide"));
  CHECK(ui->elementHasClass("hud", "field-pool-1-bar", "pips"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-meter-1-bar", "pips"));
  CHECK(warnings.has("#no-such-element"));

  REQUIRE(ui->setSkin("modern"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-meter-0-bar", "pips"));
  CHECK_FALSE(ui->elementHasClass("pause_menu", "panel", "skin-original"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-meter-0-bar", "wide"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-pool-1-bar", "pips"));
  // A class of the document's own stays: only the classes a skin names come off.
  CHECK(ui->elementHasClass("hud", "minimap", "size-medium"));

  REQUIRE(ui->setSkin("classy"));
  CHECK(ui->elementHasClass("hud", "field-meter-0-bar", "pips"));
}

TEST_CASE("a skin's layout options go on the document's body and fold along extends") {
  Content content;
  content.add("ui/skins/laid/skin.yaml", "id: laid\nname: ui_skin.laid\nextends: modern\n"
                                         "layout:\n  hud: {bars: steps, size: large}\n");
  content.add("ui/skins/relaid/skin.yaml", "id: relaid\nname: ui_skin.relaid\nextends: laid\n"
                                           "layout:\n  hud: {bars: fill}\n");
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  REQUIRE(ui->setSkin("laid"));
  loadScreens(*ui);
  CHECK(ui->elementHasClass("hud", "", "layout-bars-steps"));
  CHECK(ui->elementHasClass("hud", "", "layout-size-large"));

  REQUIRE(ui->setSkin("relaid"));
  CHECK(ui->elementHasClass("hud", "", "layout-bars-fill"));
  CHECK_FALSE(ui->elementHasClass("hud", "", "layout-bars-steps"));
  CHECK(ui->elementHasClass("hud", "", "layout-size-large"));

  REQUIRE(ui->setSkin("modern"));
  CHECK_FALSE(ui->elementHasClass("hud", "", "layout-bars-fill"));
  CHECK_FALSE(ui->elementHasClass("hud", "", "layout-size-large"));
}

// Happiness 30 of -100 to 100 in two tones: the upper tone fills 30 % of its half, or 28 % in whole
// pips of 4 %.
void setHappiness(Ui& ui) {
  ui.setSetting("hud.meter.0.value", 30.0);
  ui.setSetting("hud.meter.0.min", -100.0);
  ui.setSetting("hud.meter.0.max", 100.0);
  ui.setSetting("hud.meter.0.two_tone", true);
}

TEST_CASE(
    "a skin's layout is on before the HUD first draws and before it redraws on the switch's ui_skin") {
  SUBCASE("a document loaded under the skin draws with them when it shows") {
    Content content;
    content.add("ui/skins/classy/skin.yaml", ClassySkin);
    const SkinnedUi skinned{content, "en"};
    const auto& ui = skinned.ui;
    REQUIRE(ui->setSkin("classy"));
    loadScreens(*ui);
    setHappiness(*ui);
    ui->show("hud");
    ui->update();
    CHECK(ui->styleProperty("hud", "field-meter-0-high", "width") == "28%");
  }
  SUBCASE("a live switch has them on when the game publishes ui_skin, which redraws the HUD") {
    Content content;
    content.add("ui/skins/classy/skin.yaml", ClassySkin);
    const SkinnedUi skinned{content, "en"};
    const auto& ui = skinned.ui;
    loadScreens(*ui);
    setHappiness(*ui);
    ui->show("hud");
    ui->update();
    CHECK(ui->styleProperty("hud", "field-meter-0-high", "width") == "30%");
    // What the game does on a change of skin (apps/game UiSkinChanger): switch, then publish the
    // setting.
    REQUIRE(ui->setSkin("classy"));
    ui->setSetting(std::string{UiSkinSetting}, std::string{"classy"});
    ui->update();
    CHECK(ui->styleProperty("hud", "field-meter-0-high", "width") == "28%");
    REQUIRE(ui->setSkin("modern"));
    ui->setSetting(std::string{UiSkinSetting}, std::string{"modern"});
    ui->update();
    CHECK(ui->styleProperty("hud", "field-meter-0-high", "width") == "30%");
  }
}

TEST_CASE("a skin's classes for a document the game does not load are a warning") {
  Content content;
  content.add("ui/skins/classy/skin.yaml",
              "id: classy\nname: ui_skin.classy\nextends: modern\n"
              "document_classes:\n  huds:\n    field-status: [pips]\n");
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  loadScreens(*ui);
  REQUIRE(ui->setSkin("classy"));
  const WarningCapture warnings;
  CHECK(ui->checkSkinDocuments() == std::vector<std::string>{"huds"});
  CHECK(warnings.has("document huds"));
}

TEST_CASE("sprite sheets fold along extends: the nearest skin's sheet and sprite win") {
  Content content;
  content.memory.addFile("packs/tests/ui/test/sheet.png", fixture::whitePng(32, 32));
  content.add("ui/skins/sprites_base/skin.yaml",
              "id: sprites_base\nname: ui_skin.modern\nsprite_sheets:\n"
              "- {name: frames, image: ui/test/sheet, "
              "sprites: {corner: [0, 0, 8, 8], edge: [8, 0, 8, 8]}}\n"
              "- {name: icons, image: ui/test/sheet, sprites: {star: [0, 8, 8, 8]}}\n");
  content.add("ui/skins/sprites_near/skin.yaml",
              "id: sprites_near\nname: ui_skin.modern\nextends: sprites_base\n"
              "sprite_sheets:\n"
              "- {name: frames, image: ui/test/sheet, sprites: {corner: [16, 0, 8, 8]}}\n"
              "- {name: extra, image: ui/test/sheet, sprites: {star: [16, 8, 8, 8]}}\n");
  const WatchedUi watched{content, "en"};
  const auto& ui = watched.ui;
  const WarningCapture& warnings = watched.warnings;
  CHECK(warnings.has(
      "the skin sprites_near names the sprite star in the sprite sheets extra and icons; the one in "
      "extra is used"));
  const Skin* near = RmlUiBackend::of(ui->backend()).skins().find("sprites_near");
  REQUIRE(near != nullptr);
  const std::vector<SkinSpriteSheet> sheets =
      RmlUiBackend::of(ui->backend()).skins().spriteSheetsOf(*near);
  // frames is the near skin's own (corner moved, edge gone with the base's sheet); star is extra's,
  // so icons, left with no sprites, is dropped.
  REQUIRE(sheets.size() == 2);
  CHECK(sheets[0].name == "frames");
  REQUIRE(sheets[0].sprites.size() == 1);
  CHECK(sheets[0].sprites[0].x == 16);
  CHECK(sheets[1].name == "extra");
  REQUIRE(sheets[1].sprites.size() == 1);
  CHECK(sheets[1].sprites[0].x == 16);

  const Skin* base = RmlUiBackend::of(ui->backend()).skins().find("sprites_base");
  REQUIRE(base != nullptr);
  CHECK(RmlUiBackend::of(ui->backend()).skins().spriteSheetsOf(*base).size() == 2);
  REQUIRE(ui->setSkin("sprites_near"));
}

} // namespace dwe::ui::skintest
