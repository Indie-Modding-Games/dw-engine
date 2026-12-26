#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <optional>
#include <string>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

namespace {

UserSettings everySettingChanged() {
  return UserSettings{.ui = {.language = "es",
                             .textFont = "original",
                             .uiSkin = "test_contrast",
                             .uiAddon = "big",
                             .uiPlugins = false,
                             .translatedSigns = false,
                             .walkControl = "mouse",
                             .needBubbleStyle = "tidy_pill"},
                      .hud = {.minimap = "off",
                              .saveNotice = false,
                              .digitalTime = false,
                              .evolutionRequirements = false,
                              .statusExtras = false,
                              .canonicalStages = true,
                              .needBubbleStack = false,
                              .minimapEnemies = false,
                              .minimapItems = false,
                              .enemyHpBars = true},
                      .graphics = {.smoothMotion = false,
                                   .chibiStyle = "all",
                                   .shadows = "round",
                                   .enhancedLighting = false,
                                   .vividColors = false},
                      .sound = {.continuousMusic = false,
                                .musicVolume = 3,
                                .effectsVolume = 0,
                                .natureVolume = 4,
                                .reverb = false},
                      .rules = {.autosave = false,
                                .rareItems = true,
                                .difficulty = "easy",
                                .roamingRareChance = "percent_25",
                                .battleStartStance = "guard",
                                .chooseEggAfterLivesLost = true},
                      .tweaks = {.battleSpeed = "key",
                                 .gymSessions = 4,
                                 .quickBattleStart = true,
                                 .skipEvolution = true,
                                 .generousTalk = true,
                                 .extraToilets = true},
                      .online = {.coopDifficulty = "hard",
                                 .coopOpenToJoin = false,
                                 .coopRoam = "free",
                                 .onlineName = "Ana: #1",
                                 .onlineIcon = "egg",
                                 .onlineWins = 3,
                                 .onlineLosses = 0},
                      .app = {.freeExploration = true}};
}

} // namespace

TEST_CASE("the player's settings survive a write and a read, the UI skin with them") {
  const UserSettings settings = everySettingChanged();
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  CHECK(text->contains("ui_skin: test_contrast"));
  const auto read = parseUserSettings(*text);
  REQUIRE_MESSAGE(read.has_value(), read.error().message);
  CHECK(read->ui.language == std::optional<std::string>{"es"});
  CHECK(read->ui.textFont == std::optional<std::string>{"original"});
  CHECK(read->ui.uiSkin == std::optional<std::string>{"test_contrast"});
  CHECK(read->ui.uiAddon == std::optional<std::string>{"big"});
  CHECK(read->ui.uiPlugins == std::optional<bool>{false});
  CHECK(read->hud.minimap == std::optional<std::string>{"off"});
  CHECK(read->app.freeExploration == std::optional<bool>{true});
  CHECK(read->graphics.smoothMotion == std::optional<bool>{false});
  CHECK(read->hud.saveNotice == std::optional<bool>{false});
  CHECK(read->rules.autosave == std::optional<bool>{false});
  CHECK(read->hud.digitalTime == std::optional<bool>{false});
  CHECK(read->hud.evolutionRequirements == std::optional<bool>{false});
  CHECK(read->ui.translatedSigns == std::optional<bool>{false});
  CHECK(read->hud.statusExtras == std::optional<bool>{false});
  CHECK(read->hud.canonicalStages == std::optional<bool>{true});
  CHECK(read->rules.rareItems == std::optional<bool>{true});
  CHECK(read->ui.walkControl == std::optional<std::string>{"mouse"});
  CHECK(read->sound.continuousMusic == std::optional<bool>{false});
  CHECK(read->hud.needBubbleStack == std::optional<bool>{false});
  CHECK(read->ui.needBubbleStyle == std::optional<std::string>{"tidy_pill"});
  CHECK(read->graphics.chibiStyle == std::optional<std::string>{"all"});
  CHECK(read->hud.minimapEnemies == std::optional<bool>{false});
  CHECK(read->hud.minimapItems == std::optional<bool>{false});
  CHECK(read->graphics.shadows == std::optional<std::string>{"round"});
  CHECK(read->graphics.enhancedLighting == std::optional<bool>{false});
  CHECK(read->graphics.vividColors == std::optional<bool>{false});
  CHECK(read->sound.musicVolume == std::optional<int>{3});
  CHECK(read->sound.effectsVolume == std::optional<int>{0});
  CHECK(read->sound.natureVolume == std::optional<int>{4});
  CHECK(read->sound.reverb == std::optional<bool>{false});
  CHECK(read->tweaks.battleSpeed == std::optional<std::string>{"key"});
  CHECK(read->hud.enemyHpBars == std::optional<bool>{true});
  CHECK(read->tweaks.gymSessions == std::optional<int>{4});
  CHECK(read->online.onlineName == std::optional<std::string>{"Ana: #1"});
  CHECK(read->online.onlineIcon == std::optional<std::string>{"egg"});
  CHECK(read->online.onlineWins == std::optional<int>{3});
  CHECK(read->online.onlineLosses == std::optional<int>{0});
  CHECK(read->tweaks.quickBattleStart == std::optional<bool>{true});
  CHECK(read->rules.difficulty == std::optional<std::string>{"easy"});
  CHECK(read->online.coopDifficulty == std::optional<std::string>{"hard"});
  CHECK(read->rules.roamingRareChance == std::optional<std::string>{"percent_25"});
  CHECK(read->rules.battleStartStance == std::optional<std::string>{"guard"});
  CHECK(read->online.coopOpenToJoin == std::optional<bool>{false});
  CHECK(read->online.coopRoam == std::optional<std::string>{"free"});
  CHECK(read->tweaks.skipEvolution == std::optional<bool>{true});
  CHECK(read->rules.chooseEggAfterLivesLost == std::optional<bool>{true});
  CHECK(read->tweaks.generousTalk == std::optional<bool>{true});
  CHECK(read->tweaks.extraToilets == std::optional<bool>{true});
}

TEST_CASE("a settings file from before a setting existed leaves it to the packs") {
  const auto older = parseUserSettings("language: en\n");
  REQUIRE(older.has_value());
  CHECK_FALSE(older->ui.uiSkin.has_value());
  CHECK_FALSE(older->hud.minimap.has_value());
  CHECK_FALSE(older->app.freeExploration.has_value());
  CHECK_FALSE(older->graphics.smoothMotion.has_value());
  CHECK_FALSE(older->hud.saveNotice.has_value());
  CHECK_FALSE(older->rules.autosave.has_value());
  CHECK_FALSE(older->hud.digitalTime.has_value());
  CHECK_FALSE(older->hud.evolutionRequirements.has_value());
  CHECK_FALSE(older->ui.translatedSigns.has_value());
  CHECK_FALSE(older->hud.statusExtras.has_value());
  CHECK_FALSE(older->hud.canonicalStages.has_value());
  CHECK_FALSE(older->rules.rareItems.has_value());
  CHECK_FALSE(older->ui.walkControl.has_value());
  CHECK_FALSE(older->sound.continuousMusic.has_value());
  CHECK_FALSE(older->hud.needBubbleStack.has_value());
  CHECK_FALSE(older->ui.needBubbleStyle.has_value());
  CHECK_FALSE(older->graphics.chibiStyle.has_value());
  CHECK_FALSE(older->hud.minimapEnemies.has_value());
  CHECK_FALSE(older->hud.minimapItems.has_value());
  CHECK_FALSE(older->graphics.shadows.has_value());
  CHECK_FALSE(older->graphics.enhancedLighting.has_value());
  CHECK_FALSE(older->graphics.vividColors.has_value());
  CHECK_FALSE(older->sound.musicVolume.has_value());
  CHECK_FALSE(older->sound.effectsVolume.has_value());
  CHECK_FALSE(older->sound.natureVolume.has_value());
  CHECK_FALSE(older->tweaks.battleSpeed.has_value());
  CHECK_FALSE(older->hud.enemyHpBars.has_value());
  CHECK_FALSE(older->tweaks.gymSessions.has_value());
  CHECK_FALSE(older->tweaks.quickBattleStart.has_value());
  CHECK_FALSE(older->rules.difficulty.has_value());
  CHECK_FALSE(older->tweaks.skipEvolution.has_value());
  CHECK_FALSE(older->tweaks.generousTalk.has_value());
  CHECK_FALSE(older->tweaks.extraToilets.has_value());
  CHECK_FALSE(older->rules.chooseEggAfterLivesLost.has_value());
  CHECK_FALSE(formatUserSettings(UserSettings{})->contains("ui_skin"));
}

TEST_CASE("settings of the removed bug-fix options still load and are dropped on the next save") {
  const auto old = parseUserSettings(
      "language: en\nchoice_cancel_closes: true\nfair_sickness_chance: true\n"
      "fair_evolution_average: false\nfair_move_forgetting: true\nfair_card_stock: true\n"
      "art_fixes: true\nskip_evolution: true\n");
  REQUIRE_MESSAGE(old.has_value(), old.error().message);
  CHECK(old->ui.language == std::optional<std::string>{"en"});
  CHECK(old->tweaks.skipEvolution == std::optional<bool>{true});
  const auto text = formatUserSettings(*old);
  REQUIRE(text.has_value());
  for (const char* key : {"choice_cancel_closes", "fair_sickness_chance", "fair_evolution_average",
                          "fair_move_forgetting", "fair_card_stock", "art_fixes"}) {
    CAPTURE(key);
    CHECK_FALSE(text->contains(key));
  }
}

TEST_CASE("the player's settings file is written and read back") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  CHECK_FALSE(loadUserSettings(file).ui.uiSkin.has_value());
  saveUserSettings(file, UserSettings{.ui = {.uiSkin = "modern"}, .hud = {.minimap = "on"}});
  CHECK(loadUserSettings(file).ui.uiSkin == std::optional<std::string>{"modern"});
  CHECK(loadUserSettings(file).hud.minimap == std::optional<std::string>{"on"});
}

TEST_CASE("the launcher's choices are written and read back") {
  UserSettings settings;
  settings.app.launcherAutoStart = true;
  settings.app.launcherDownloadOnNotice = false;
  settings.app.fpsLimit = 30;
  settings.app.lowPower = true;
  settings.app.refreshRate = 120;
  settings.app.touchScale = 130;
  settings.app.touchOpacity = 50;
  const auto text = formatUserSettings(settings);
  REQUIRE(text);
  const auto read = parseUserSettings(*text);
  REQUIRE_MESSAGE(read.has_value(), read.error().message);
  CHECK(read->app.launcherAutoStart == std::optional<bool>{true});
  CHECK(read->app.launcherDownloadOnNotice == std::optional<bool>{false});
  CHECK(read->app.fpsLimit == std::optional<int>{30});
  CHECK(read->app.lowPower == std::optional<bool>{true});
  CHECK(read->app.refreshRate == std::optional<int>{120});
  CHECK(read->app.touchScale == std::optional<int>{130});
  CHECK(read->app.touchOpacity == std::optional<int>{50});
  // Not chosen: nothing is written, so an older file has none of the keys.
  const auto empty = formatUserSettings(UserSettings{});
  REQUIRE(empty);
  CHECK_FALSE(empty->contains("launcher_auto_start"));
  CHECK_FALSE(empty->contains("fps_limit"));
  CHECK_FALSE(empty->contains("touch_scale"));
}

TEST_CASE("3D characters are on until the player turns them off, and the choice is saved") {
  const UserSettings fresh;
  CHECK(fresh.graphics.modelCharacters.value_or(true));
  const auto read = parseUserSettings("model_characters: false\n");
  REQUIRE(read);
  CHECK(read->graphics.modelCharacters == std::optional<bool>{false});
}

} // namespace dwe::app

TEST_CASE("the developer switches a player turned on go off once, when they leave the menus") {
  dwe::app::UserSettings settings;
  settings.app.freeExploration = true;
  settings.app.devTools = true;
  settings.tweaks.extraToilets = true;
  CHECK(dwe::app::migrateDevOptions(settings));
  CHECK(settings.app.freeExploration == false);
  CHECK(settings.app.devTools == false);
  CHECK(settings.tweaks.extraToilets == true);
  CHECK(settings.app.devOptionsMoved == true);

  // Turned on again from the developer menu, they stay: the move happens once.
  settings.app.freeExploration = true;
  settings.app.devTools = true;
  CHECK_FALSE(dwe::app::migrateDevOptions(settings));
  CHECK(settings.app.freeExploration == true);
  CHECK(settings.app.devTools == true);

  auto text = dwe::app::formatUserSettings(settings);
  REQUIRE(text.has_value());
  auto read = dwe::app::parseUserSettings(*text);
  REQUIRE(read.has_value());
  CHECK(read->app.devOptionsMoved == true);
  CHECK_FALSE(dwe::app::migrateDevOptions(*read));

  dwe::app::UserSettings untouched;
  CHECK(dwe::app::migrateDevOptions(untouched));
  CHECK_FALSE(untouched.app.freeExploration.has_value());
  CHECK_FALSE(untouched.app.devTools.has_value());
}

TEST_CASE("only one who played before the two styles is told of them, and once") {
  dwe::app::UserSettings fresh;
  dwe::app::markStylesTold(fresh);
  CHECK(fresh.app.stylesTold == true);

  auto played = dwe::app::parseUserSettings("dev_options_moved: true\n");
  REQUIRE(played.has_value());
  dwe::app::markStylesTold(*played);
  CHECK(played->app.stylesTold == false);

  played->app.stylesTold = true;
  const auto text = dwe::app::formatUserSettings(*played);
  REQUIRE(text.has_value());
  auto told = dwe::app::parseUserSettings(*text);
  REQUIRE(told.has_value());
  dwe::app::markStylesTold(*told);
  CHECK(told->app.stylesTold == true);
}
