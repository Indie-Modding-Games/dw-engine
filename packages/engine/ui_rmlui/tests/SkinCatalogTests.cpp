#include <LocalizationCatalog.hpp>
#include <RmlUiBackend.hpp>
#include <SkinCatalog.hpp>
#include <Ui.hpp>
#include <UiSkin.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "SkinSwitchFixture.hpp"

namespace dwe::ui::skintest {

namespace {

// Whether the skin marks as its own (skin-original) the panels of the screens drawn on the
// collections sheet and the discard list's frame, so the modern look's rules stay off them.
void checkSheetScreensMarked(const Ui& ui) {
  CHECK(ui.elementHasClass("collections", "panel", "skin-original"));
  CHECK(ui.elementHasClass("care_achievements", "panel", "skin-original"));
  CHECK(ui.elementHasClass("discard_menu", "frame", "skin-original"));
}

// The screens a skin styles or lays out, its own and those of the pickable skins it extends.
std::set<std::string> screensStyledBy(const SkinCatalog& skins, std::string_view id) {
  std::set<std::string> screens;
  for (const Skin* link = skins.find(id); link != nullptr && !link->hidden;
       link = link->extends ? skins.find(*link->extends) : nullptr) {
    for (const auto& [screen, look] : link->screens) {
      if (!look.styles.empty() || look.document) {
        screens.insert(screen);
      }
    }
  }
  return screens;
}

} // namespace

TEST_CASE(
    "without the disc's art the UI starts with the fallback, modern, and a mod pack adds a skin") {
  Content content;
  const WatchedUi watched{content, "es"};
  const auto& ui = watched.ui;
  const WarningCapture& warnings = watched.warnings;
  CHECK(skinIds(*ui) == std::vector<std::string>{"modern", "test_contrast"});
  CHECK(warnings.has("the skin original is left out"));
  CHECK(RmlUiBackend::of(ui->backend()).skins().defaultSkin() == "modern");
  CHECK(ui->skin() == "modern");
  const Skin* added = RmlUiBackend::of(ui->backend()).skins().find("test_contrast");
  REQUIRE(added != nullptr);
  CHECK(watched.texts.text(added->nameKey) == "Contraste de prueba");
  CHECK(watched.texts.text(RmlUiBackend::of(ui->backend()).skins().find("modern")->nameKey) ==
        "Moderno");
}

TEST_CASE(
    "with the disc's art the UI starts with the original skin, and every screen loads under it cleanly") {
  Content content;
  addOriginalArt(content);
  const WatchedUi watched{content, "es"};
  const auto& ui = watched.ui;
  const WarningCapture& warnings = watched.warnings;
  CHECK(skinIds(*ui) == std::vector<std::string>{"devvago", "disc", "modern", "original", "pixel",
                                                 "ribbon", "test_contrast"});
  CHECK(RmlUiBackend::of(ui->backend()).skins().defaultSkin() == "original");
  CHECK(ui->skin() == "original");
  CHECK(watched.texts.text(RmlUiBackend::of(ui->backend()).skins().find("original")->nameKey) ==
        "Original");
  // The modern look stays the base of the chain and the start's fallback, but the player is not
  // offered it: `offered` leaves it out while `find` still resolves it.
  CHECK(ui->offeredSkins() ==
        std::vector<std::string>{"devvago", "original", "pixel", "ribbon", "test_contrast"});
  CHECK(RmlUiBackend::of(ui->backend()).skins().find("modern") != nullptr);
  // With the screens that share the pause menu's panel, whose panel the skin marks as its own
  // (skin-original), so the modern look's rules stay off it.
  loadEveryScreen(*ui);
  CHECK(ui->checkSkinDocuments().empty());
  CHECK(ui->elementHasClass("pause_menu", "panel", "skin-original"));
  CHECK(ui->elementHasClass("dialog", "panel", "skin-original"));
  checkSheetScreensMarked(*ui);
  // The skin marks the field bars to fill in whole pips, as the original.
  CHECK(ui->elementHasClass("hud", "field-meter-0-bar", "pips"));
  // Nothing in the skin is refused (RmlUi's own complaints come as warnings too). The stand-in
  // packs have no bitmap font, which is warned about whatever the skin.
  for (const std::string& line : warnings.all()) {
    CHECK_MESSAGE(line.contains("font/main"), line);
  }
  // A switch away takes the classes off, and back puts them on again.
  REQUIRE(ui->setSkin("modern"));
  CHECK_FALSE(ui->elementHasClass("hud", "field-meter-0-bar", "pips"));
  CHECK_FALSE(ui->elementHasClass("pause_menu", "panel", "skin-original"));
  REQUIRE(ui->setSkin("original"));
  CHECK(ui->elementHasClass("hud", "field-meter-0-bar", "pips"));
}

TEST_CASE(
    "the devvago skin loads every screen cleanly, and its layout options reach the documents") {
  Content content;
  addOriginalArt(content);
  const WatchedUi watched{content, "es"};
  const auto& ui = watched.ui;
  const WarningCapture& warnings = watched.warnings;
  const Skin* devvago = RmlUiBackend::of(ui->backend()).skins().find("devvago");
  REQUIRE(devvago != nullptr);
  CHECK(watched.texts.text(devvago->nameKey) == "DevVago");
  CHECK(devvago->extends == std::optional<std::string>{"modern"});
  // Its own options, and the modern look's for the rest.
  const SkinScreenLayout pause =
      RmlUiBackend::of(ui->backend()).skins().layoutOf(*devvago, "pause_menu");
  CHECK(pause ==
        SkinScreenLayout{
            {"box", "modern"}, {"medals", "profile"}, {"menu", "original"}, {"tabs", "minimal"}});
  const SkinScreenLayout partner =
      RmlUiBackend::of(ui->backend()).skins().layoutOf(*devvago, "partner_menu");
  CHECK(partner ==
        SkinScreenLayout{
            {"box", "modern"}, {"menu", "modern"}, {"pages", "compact"}, {"pool", "current"}});
  CHECK(RmlUiBackend::of(ui->backend()).skins().layoutOf(*devvago, "battle").at("menu") ==
        "modern");
  CHECK(RmlUiBackend::of(ui->backend()).skins().layoutOf(*devvago, "battle").at("strip") ==
        "cards");
  CHECK(RmlUiBackend::of(ui->backend()).skins().layoutOf(*devvago, "main_menu").at("menu") ==
        "original");
  CHECK(RmlUiBackend::of(ui->backend()).skins().layoutOf(*devvago, "main_menu").at("picture") ==
        "modern");
  // No other skin of the game pack sets the options only devvago uses.
  constexpr std::array<std::string_view, 4> Others{"modern", "original", "pixel", "ribbon"};
  for (const std::string_view other : Others) {
    const Skin* skin = RmlUiBackend::of(ui->backend()).skins().find(other);
    REQUIRE(skin != nullptr);
    CHECK_FALSE(
        RmlUiBackend::of(ui->backend()).skins().layoutOf(*skin, "pause_menu").contains("tabs"));
    CHECK_FALSE(
        RmlUiBackend::of(ui->backend()).skins().layoutOf(*skin, "pause_menu").contains("medals"));
    CHECK_FALSE(
        RmlUiBackend::of(ui->backend()).skins().layoutOf(*skin, "partner_menu").contains("pool"));
    CHECK(RmlUiBackend::of(ui->backend()).skins().layoutOf(*skin, "partner_menu").at("pages") !=
          "compact");
  }

  loadEveryScreen(*ui);
  REQUIRE(ui->setSkin("devvago"));
  CHECK(ui->checkSkinDocuments().empty());
  checkSheetScreensMarked(*ui);
  CHECK(ui->elementHasClass("pause_menu", "", "layout-tabs-minimal"));
  CHECK(ui->elementHasClass("pause_menu", "", "layout-medals-profile"));
  CHECK(ui->elementHasClass("partner_menu", "", "layout-pages-compact"));
  CHECK(ui->elementHasClass("partner_menu", "", "layout-pool-current"));
  CHECK(ui->elementHasClass("pause_menu", "panel", "skin-original"));
  for (const std::string& line : warnings.all()) {
    CHECK_MESSAGE(line.contains("font/main"), line);
  }
  REQUIRE(ui->setSkin("original"));
  CHECK_FALSE(ui->elementHasClass("pause_menu", "", "layout-tabs-minimal"));
  CHECK_FALSE(ui->elementHasClass("partner_menu", "", "layout-pages-compact"));
}

TEST_CASE(
    "a skin that cannot be read, lacks an asset or extends a skin that is not offered is left out") {
  Content content;
  content.add("ui/skins/renamed/skin.yaml", "id: other\nname: ui_skin.renamed\n");
  content.add("ui/skins/no_style/skin.yaml",
              "id: no_style\nname: ui_skin.no_style\ntheme: [ui/skins/no_style/x]\n");
  content.add("ui/skins/orphan/skin.yaml", "id: orphan\nname: ui_skin.orphan\nextends: nowhere\n");
  content.add("ui/skins/loop_a/skin.yaml", "id: loop_a\nname: ui_skin.loop_a\nextends: loop_b\n");
  content.add("ui/skins/loop_b/skin.yaml", "id: loop_b\nname: ui_skin.loop_b\nextends: loop_a\n");
  content.add("ui/skins/broken/skin.yaml", "id: broken\nname: [\n");
  content.add("ui/skins/framed/skin.yaml", FramedSkin);
  const WatchedUi watched{content, "en"};
  const auto& ui = watched.ui;
  const WarningCapture& warnings = watched.warnings;
  // framed names a document the packs lack.
  CHECK(skinIds(*ui) == std::vector<std::string>{"modern", "test_contrast"});
  CHECK(warnings.has("the skin orphan is left out: it extends 'nowhere', which is not offered"));
  CHECK(warnings.has("the skin loop_a is left out: it extends"));
  CHECK(warnings.has("the skin loop_b is left out: it extends"));
  CHECK(warnings.has("which comes back to it through extends"));
}

TEST_CASE(
    "without a skin the packs name, the UI starts with none and the documents keep their own style") {
  Content content;
  content.add("ui/ui_skin.yaml", "default: nowhere\n");
  content.add("ui/test/document.rml", TestDocument);
  content.add("ui/test/logic.lua", TestLogic);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  CHECK(ui->skin().empty());
  REQUIRE(ui->loadDocument("test", idOf("ui/test/document")));
  ui->update();
  const std::string own = ui->styleProperty("test", "", "color");
  REQUIRE(ui->setSkin("modern"));
  ui->update();
  CHECK(ui->styleProperty("test", "", "color") != own);
}

TEST_CASE("a default the packs do not offer gives way to the fallback ui/ui_skin.yaml names") {
  Content content;
  content.add("ui/ui_skin.yaml", "default: nowhere\nfallback: modern\n");
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  CHECK(RmlUiBackend::of(ui->backend()).skins().defaultSkin() == "modern");
  CHECK(ui->skin() == "modern");
}

TEST_CASE("every skin the player can pick styles each screen another pickable skin styles") {
  Content content;
  addOriginalArt(content);
  const SkinnedUi skinned{content, "en"};
  const auto& ui = skinned.ui;
  const SkinCatalog& skins = RmlUiBackend::of(ui->backend()).skins();
  std::vector<std::string> picked = skins.offered();
  std::erase(picked, std::string{"test_contrast"});
  REQUIRE(picked == std::vector<std::string>{"devvago", "original", "pixel", "ribbon"});
  std::set<std::string> everyLook;
  for (const std::string& id : picked) {
    everyLook.insert_range(screensStyledBy(skins, id));
  }
  for (const std::string& id : picked) {
    const std::set<std::string> own = screensStyledBy(skins, id);
    for (const std::string& screen : everyLook) {
      CHECK_MESSAGE(own.contains(screen),
                    std::format("{} leaves {} to the hidden modern look", id, screen));
    }
  }
}

} // namespace dwe::ui::skintest
