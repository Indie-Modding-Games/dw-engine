#include <dwe/test_support/temp_folder.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <optional>
#include <string>

#include "user_settings.hpp"

namespace dwe::app {

TEST_CASE("the player's settings survive a write and a read, the UI skin with them") {
  const UserSettings settings{.language = "es",
                              .textFont = "original",
                              .uiSkin = "test_contrast",
                              .uiAddon = "big",
                              .uiPlugins = false,
                              .minimap = "off",
                              .freeExploration = true,
                              .smoothMotion = false,
                              .saveNotice = false,
                              .autosave = false,
                              .digitalTime = false,
                              .evolutionRequirements = false,
                              .translatedSigns = false,
                              .statusExtras = false,
                              .canonicalStages = true,
                              .rareItems = true,
                              .walkControl = "mouse",
                              .continuousMusic = false,
                              .needBubbleStack = false,
                              .worldMap = std::nullopt,
                              .chibiStyle = "all",
                              .minimapEnemies = false,
                              .minimapItems = false,
                              .shadows = "round",
                              .enhancedLighting = false,
                              .vividColors = false,
                              .musicVolume = 3,
                              .effectsVolume = 0,
                              .reverb = false,
                              .battleSpeed = "key",
                              .enemyHpBars = true,
                              .gymSessions = 4,
                              .quickBattleStart = true,
                              .difficulty = "easy",
                              .coopDifficulty = "hard",
                              .coopOpenToJoin = false,
                              .coopRoam = "free",
                              .roamingRareChance = "percent_25",
                              .battleStartStance = "guard",
                              .skipEvolution = true,
                              .chooseEggAfterLivesLost = true,
                              .generousTalk = true,
                              .extraToilets = true,
                              .onlineName = "Ana: #1",
                              .onlineIcon = "egg",
                              .onlineWins = 3,
                              .onlineLosses = 0};
  const auto text = formatUserSettings(settings);
  REQUIRE(text.has_value());
  CHECK(text->contains("ui_skin: test_contrast"));
  const auto read = parseUserSettings(*text);
  REQUIRE_MESSAGE(read.has_value(), read.error().message);
  CHECK(read->language == std::optional<std::string>{"es"});
  CHECK(read->textFont == std::optional<std::string>{"original"});
  CHECK(read->uiSkin == std::optional<std::string>{"test_contrast"});
  CHECK(read->uiAddon == std::optional<std::string>{"big"});
  CHECK(read->uiPlugins == std::optional<bool>{false});
  CHECK(read->minimap == std::optional<std::string>{"off"});
  CHECK(read->freeExploration == std::optional<bool>{true});
  CHECK(read->smoothMotion == std::optional<bool>{false});
  CHECK(read->saveNotice == std::optional<bool>{false});
  CHECK(read->autosave == std::optional<bool>{false});
  CHECK(read->digitalTime == std::optional<bool>{false});
  CHECK(read->evolutionRequirements == std::optional<bool>{false});
  CHECK(read->translatedSigns == std::optional<bool>{false});
  CHECK(read->statusExtras == std::optional<bool>{false});
  CHECK(read->canonicalStages == std::optional<bool>{true});
  CHECK(read->rareItems == std::optional<bool>{true});
  CHECK(read->walkControl == std::optional<std::string>{"mouse"});
  CHECK(read->continuousMusic == std::optional<bool>{false});
  CHECK(read->needBubbleStack == std::optional<bool>{false});
  CHECK(read->chibiStyle == std::optional<std::string>{"all"});
  CHECK(read->minimapEnemies == std::optional<bool>{false});
  CHECK(read->minimapItems == std::optional<bool>{false});
  CHECK(read->shadows == std::optional<std::string>{"round"});
  CHECK(read->enhancedLighting == std::optional<bool>{false});
  CHECK(read->vividColors == std::optional<bool>{false});
  CHECK(read->musicVolume == std::optional<int>{3});
  CHECK(read->effectsVolume == std::optional<int>{0});
  CHECK(read->reverb == std::optional<bool>{false});
  CHECK(read->battleSpeed == std::optional<std::string>{"key"});
  CHECK(read->enemyHpBars == std::optional<bool>{true});
  CHECK(read->gymSessions == std::optional<int>{4});
  CHECK(read->onlineName == std::optional<std::string>{"Ana: #1"});
  CHECK(read->onlineIcon == std::optional<std::string>{"egg"});
  CHECK(read->onlineWins == std::optional<int>{3});
  CHECK(read->onlineLosses == std::optional<int>{0});
  CHECK(read->quickBattleStart == std::optional<bool>{true});
  CHECK(read->difficulty == std::optional<std::string>{"easy"});
  CHECK(read->coopDifficulty == std::optional<std::string>{"hard"});
  CHECK(read->roamingRareChance == std::optional<std::string>{"percent_25"});
  CHECK(read->battleStartStance == std::optional<std::string>{"guard"});
  CHECK(read->coopOpenToJoin == std::optional<bool>{false});
  CHECK(read->coopRoam == std::optional<std::string>{"free"});
  CHECK(read->skipEvolution == std::optional<bool>{true});
  CHECK(read->chooseEggAfterLivesLost == std::optional<bool>{true});
  CHECK(read->generousTalk == std::optional<bool>{true});
  CHECK(read->extraToilets == std::optional<bool>{true});

  // A file from before the setting existed, or without the choice made, leaves it to the packs.
  const auto older = parseUserSettings("language: en\n");
  REQUIRE(older.has_value());
  CHECK_FALSE(older->uiSkin.has_value());
  CHECK_FALSE(older->minimap.has_value());
  CHECK_FALSE(older->freeExploration.has_value());
  CHECK_FALSE(older->smoothMotion.has_value());
  CHECK_FALSE(older->saveNotice.has_value());
  CHECK_FALSE(older->autosave.has_value());
  CHECK_FALSE(older->digitalTime.has_value());
  CHECK_FALSE(older->evolutionRequirements.has_value());
  CHECK_FALSE(older->translatedSigns.has_value());
  CHECK_FALSE(older->statusExtras.has_value());
  CHECK_FALSE(older->canonicalStages.has_value());
  CHECK_FALSE(older->rareItems.has_value());
  CHECK_FALSE(older->walkControl.has_value());
  CHECK_FALSE(older->continuousMusic.has_value());
  CHECK_FALSE(older->needBubbleStack.has_value());
  CHECK_FALSE(older->chibiStyle.has_value());
  CHECK_FALSE(older->minimapEnemies.has_value());
  CHECK_FALSE(older->minimapItems.has_value());
  CHECK_FALSE(older->shadows.has_value());
  CHECK_FALSE(older->enhancedLighting.has_value());
  CHECK_FALSE(older->vividColors.has_value());
  CHECK_FALSE(older->musicVolume.has_value());
  CHECK_FALSE(older->effectsVolume.has_value());
  CHECK_FALSE(older->battleSpeed.has_value());
  CHECK_FALSE(older->enemyHpBars.has_value());
  CHECK_FALSE(older->gymSessions.has_value());
  CHECK_FALSE(older->quickBattleStart.has_value());
  CHECK_FALSE(older->difficulty.has_value());
  CHECK_FALSE(older->skipEvolution.has_value());
  CHECK_FALSE(older->generousTalk.has_value());
  CHECK_FALSE(older->extraToilets.has_value());
  CHECK_FALSE(older->chooseEggAfterLivesLost.has_value());
  CHECK_FALSE(formatUserSettings(UserSettings{})->contains("ui_skin"));
}

TEST_CASE("settings of the removed bug-fix options still load and are dropped on the next save") {
  const auto old = parseUserSettings(
      "language: en\nchoice_cancel_closes: true\nfair_sickness_chance: true\n"
      "fair_evolution_average: false\nfair_move_forgetting: true\nfair_card_stock: true\n"
      "art_fixes: true\nskip_evolution: true\n");
  REQUIRE_MESSAGE(old.has_value(), old.error().message);
  CHECK(old->language == std::optional<std::string>{"en"});
  CHECK(old->skipEvolution == std::optional<bool>{true});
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
  CHECK_FALSE(loadUserSettings(file).uiSkin.has_value());
  saveUserSettings(file, UserSettings{.language = std::nullopt,
                                      .textFont = std::nullopt,
                                      .uiSkin = "modern",
                                      .uiAddon = std::nullopt,
                                      .uiPlugins = std::nullopt,
                                      .minimap = "on"});
  CHECK(loadUserSettings(file).uiSkin == std::optional<std::string>{"modern"});
  CHECK(loadUserSettings(file).minimap == std::optional<std::string>{"on"});
}

TEST_CASE("the launcher's phone options are written and read back") {
  UserSettings settings;
  settings.fpsLimit = 30;
  settings.lowPower = true;
  settings.refreshRate = 120;
  settings.touchScale = 130;
  settings.touchOpacity = 50;
  settings.launcherTextSize = 2;
  settings.launcherHighContrast = true;
  settings.launcherSeenVersion = "0.1.0";
  const auto text = formatUserSettings(settings);
  REQUIRE(text);
  const auto read = parseUserSettings(*text);
  REQUIRE(read);
  CHECK(read->fpsLimit == std::optional<int>{30});
  CHECK(read->lowPower == std::optional<bool>{true});
  CHECK(read->refreshRate == std::optional<int>{120});
  CHECK(read->touchScale == std::optional<int>{130});
  CHECK(read->touchOpacity == std::optional<int>{50});
  CHECK(read->launcherTextSize == std::optional<int>{2});
  CHECK(read->launcherHighContrast == std::optional<bool>{true});
  CHECK(read->launcherSeenVersion == std::optional<std::string>{"0.1.0"});
  // Not chosen: nothing is written, so an older file has none of the keys.
  const auto empty = formatUserSettings(UserSettings{});
  REQUIRE(empty);
  CHECK_FALSE(empty->contains("fps_limit"));
  CHECK_FALSE(empty->contains("touch_scale"));
  CHECK_FALSE(empty->contains("launcher_high_contrast"));
}

} // namespace dwe::app

TEST_CASE("the developer switches a player turned on go off once, when they leave the menus") {
  dwe::app::UserSettings settings;
  settings.freeExploration = true;
  settings.devTools = true;
  settings.extraToilets = true;
  CHECK(dwe::app::migrateDevOptions(settings));
  CHECK(settings.freeExploration == false);
  CHECK(settings.devTools == false);
  CHECK(settings.extraToilets == true);
  CHECK(settings.devOptionsMoved == true);

  // Turned on again from the developer menu, they stay: the move happens once.
  settings.freeExploration = true;
  settings.devTools = true;
  CHECK_FALSE(dwe::app::migrateDevOptions(settings));
  CHECK(settings.freeExploration == true);
  CHECK(settings.devTools == true);

  auto text = dwe::app::formatUserSettings(settings);
  REQUIRE(text.has_value());
  auto read = dwe::app::parseUserSettings(*text);
  REQUIRE(read.has_value());
  CHECK(read->devOptionsMoved == true);
  CHECK_FALSE(dwe::app::migrateDevOptions(*read));

  dwe::app::UserSettings untouched;
  CHECK(dwe::app::migrateDevOptions(untouched));
  CHECK_FALSE(untouched.freeExploration.has_value());
  CHECK_FALSE(untouched.devTools.has_value());
}
