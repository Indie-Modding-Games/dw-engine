#include <dwe/assets/file_system.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/test_support/temp_folder.hpp>
#include <dwe/ui/skin.hpp>
#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "SkinTestContent.hpp"
#include "common.hpp"
#include "core/settings/UserSettings.hpp"
#include "core/skins/UiSkinSetting.hpp"
#include "language.hpp"

namespace dwe::app {
namespace {

using testing::Content;
using testing::DiscArt;

} // namespace

TEST_CASE("the main menu's multiplayer entry opens the multiplayer hub") {
  const auto checkLayout = [](Content& content, std::string_view label) {
    content.load(MainMenuDocument);
    content.load("online_hub");
    content.load("online_rooms");
    content.load("online_room");
    content.ui->show(MainMenuDocument, true);
    content.ui->update();
    CHECK(content.ui->elementText(MainMenuDocument, "multiplayer") == label);
    CHECK_FALSE(content.ui->elementHasClass(MainMenuDocument, "multiplayer", "hidden"));
    const auto point = content.ui->elementCenter(MainMenuDocument, "multiplayer");
    REQUIRE(point.has_value());
    static_cast<void>(content.ui->handleEvent(platform::MouseMoved{.x = point->x, .y = point->y}));
    static_cast<void>(content.ui->handleEvent(
        platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = true}));
    static_cast<void>(content.ui->handleEvent(
        platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = false}));
    content.ui->update();
    CHECK_FALSE(content.ui->isVisible(MainMenuDocument));
    CHECK(content.ui->isVisible("online_hub"));
    CHECK_FALSE(content.ui->isVisible("online_rooms"));
  };
  {
    Content modern;
    checkLayout(modern, "Multiplayer");
  }
  {
    Content original{DiscArt::Extracted};
    checkLayout(original, "MULTIPLAYER");
  }
}

TEST_CASE("the start skin is --ui-skin, else the saved one, else the packs' default") {
  const std::optional<std::string> none;
  CHECK(startUiSkin(std::string{"modern"}, std::string{"test_contrast"}) ==
        std::optional<std::string>{"modern"});
  CHECK(startUiSkin(none, std::string{"test_contrast"}) ==
        std::optional<std::string>{"test_contrast"});
  CHECK_FALSE(startUiSkin(none, none).has_value());

  // Only one UI may exist at a time: each run is a scope of its own.
  {
    Content content;
    applyStartUiSkin(*content.ui, startUiSkin(none, std::string{"test_contrast"}));
    CHECK(content.ui->skin() == "test_contrast");
    CHECK(content.published() == ui::UiValue{std::string{"test_contrast"}});
  }
  // Nothing chosen keeps the packs' default: the original look, or the modern one when the disc's
  // art is missing; a skin the packs do not offer keeps it too, with a warning.
  {
    Content defaults{DiscArt::Extracted};
    applyStartUiSkin(*defaults.ui, startUiSkin(none, none));
    CHECK(defaults.ui->skin() == "original");
    CHECK(defaults.published() == ui::UiValue{std::string{"original"}});
  }
  {
    Content withoutArt;
    applyStartUiSkin(*withoutArt.ui, startUiSkin(none, none));
    CHECK(withoutArt.ui->skin() == "modern");
    CHECK(withoutArt.published() == ui::UiValue{std::string{"modern"}});
  }
  {
    Content unknown;
    applyStartUiSkin(*unknown.ui,
                     startUiSkin(std::string{"missing"}, std::string{"test_contrast"}));
    CHECK(unknown.ui->skin() == "modern");
    CHECK(unknown.published() == ui::UiValue{std::string{"modern"}});
  }
}

TEST_CASE(
    "a skin the player saved stays theirs when the packs' default changes; an unset one takes the default") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "ui_skin.yaml";
  // Before the default became the original look, a player chose the modern one and it was saved.
  saveUserSettings(file, UserSettings{.language = std::nullopt,
                                      .textFont = std::nullopt,
                                      .uiSkin = "modern",
                                      .uiAddon = std::nullopt,
                                      .uiPlugins = std::nullopt,
                                      .minimap = std::nullopt});
  {
    Content content{DiscArt::Extracted};
    applyStartUiSkin(*content.ui, startUiSkin(std::nullopt, loadUserSettings(file).uiSkin));
    CHECK(content.ui->skin() == "modern");
  }
  // A player who never chose one gets the new default.
  saveUserSettings(file, UserSettings{.language = "es",
                                      .textFont = std::nullopt,
                                      .uiSkin = std::nullopt,
                                      .uiAddon = std::nullopt,
                                      .uiPlugins = std::nullopt,
                                      .minimap = std::nullopt});
  {
    Content content{DiscArt::Extracted};
    const UserSettings unset = loadUserSettings(file);
    CHECK_FALSE(unset.uiSkin.has_value());
    applyStartUiSkin(*content.ui, startUiSkin(std::nullopt, unset.uiSkin));
    CHECK(content.ui->skin() == "original");
  }
}

TEST_CASE(
    "a change of skin switches the UI, publishes it and saves it, and the next start reads it back") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "ui_skin.yaml";
  {
    Content content;
    UserSettings settings = loadUserSettings(file);
    applyStartUiSkin(*content.ui, startUiSkin(std::nullopt, settings.uiSkin));
    UiSkinChanger changer{*content.ui, settings, file};
    changer.change("test_contrast");
    CHECK(content.ui->skin() == "test_contrast");
    CHECK(content.published() == ui::UiValue{std::string{"test_contrast"}});
    CHECK(settings.uiSkin == std::optional<std::string>{"test_contrast"});
    // An id the packs do not offer changes nothing, saved or shown.
    changer.change("missing");
    CHECK(content.ui->skin() == "test_contrast");
  }
  {
    Content next;
    const UserSettings saved = loadUserSettings(file);
    CHECK(saved.uiSkin == std::optional<std::string>{"test_contrast"});
    applyStartUiSkin(*next.ui, startUiSkin(std::nullopt, saved.uiSkin));
    CHECK(next.ui->skin() == "test_contrast");
  }
}

TEST_CASE("a saved legacy skin starts as its current id; the renamed pixel skin keeps it") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  saveUserSettings(file, UserSettings{.language = "es",
                                      .textFont = std::nullopt,
                                      .uiSkin = "legacy",
                                      .uiAddon = std::nullopt,
                                      .uiPlugins = std::nullopt,
                                      .minimap = std::nullopt});
  const UserSettings saved = loadUserSettings(file);
  CHECK(startUiSkin(std::nullopt, saved.uiSkin) == std::optional<std::string>{"original"});
  // --ui-skin is the player's own choice of the run, taken as it is.
  CHECK(startUiSkin(std::string{"legacy"}, saved.uiSkin) == std::optional<std::string>{"legacy"});
  Content content{DiscArt::Extracted};
  CHECK(content.ui->skins().find("legacy") == nullptr);
  applyStartUiSkin(*content.ui, startUiSkin(std::nullopt, saved.uiSkin));
  CHECK(content.ui->skin() == "original");
  CHECK(content.published() == ui::UiValue{std::string{"original"}});

  // A player who chose the pixel skin while its id was still `new` keeps it after the rename.
  saveUserSettings(file, UserSettings{.language = "es",
                                      .textFont = std::nullopt,
                                      .uiSkin = "new",
                                      .uiAddon = std::nullopt,
                                      .uiPlugins = std::nullopt,
                                      .minimap = std::nullopt});
  CHECK(startUiSkin(std::nullopt, loadUserSettings(file).uiSkin) ==
        std::optional<std::string>{"pixel"});
}

TEST_CASE("a saved `new`, the pixel skin's id before the rename, starts as the pixel skin") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  saveUserSettings(file, UserSettings{.language = "es",
                                      .textFont = std::nullopt,
                                      .uiSkin = "new",
                                      .uiAddon = std::nullopt,
                                      .uiPlugins = std::nullopt,
                                      .minimap = std::nullopt});
  {
    Content next{DiscArt::Extracted};
    applyStartUiSkin(*next.ui, startUiSkin(std::nullopt, loadUserSettings(file).uiSkin));
    CHECK(next.ui->skin() == "pixel");
    CHECK(next.published() == ui::UiValue{std::string{"pixel"}});
  }
}

TEST_CASE("a boot asks the skin until one is chosen, unless the command line names one") {
  CHECK(asksUiSkin(std::nullopt, std::nullopt, 2));
  CHECK_FALSE(asksUiSkin(std::nullopt, std::string{"pixel"}, 2));
  CHECK_FALSE(asksUiSkin(std::string{"modern"}, std::nullopt, 2));
  // Nothing to choose from.
  CHECK_FALSE(asksUiSkin(std::nullopt, std::nullopt, 1));
}

TEST_CASE("a boot asks the language until one is chosen, unless the command line names one") {
  CHECK(asksLanguage(std::nullopt, std::nullopt));
  CHECK_FALSE(asksLanguage(std::nullopt, std::string{"es"}));
  CHECK_FALSE(asksLanguage(std::string{"en"}, std::nullopt));
}

} // namespace dwe::app
