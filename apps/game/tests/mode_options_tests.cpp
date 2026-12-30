#include <FileSystem.hpp>
#include <GameMode.hpp>
#include <ModeCatalog.hpp>
#include <Ui.hpp>
#include <UiFrame.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "GamePackUi.hpp"
#include "OwnOptions.hpp"
#include "core/settings/StyleOptions.hpp"
#include "core/settings/UserSettings.hpp"
#include "mode_options.hpp"
#include "new_game_mode.hpp"
#include "rule_options.hpp"

using dwe::app::mapArtOf;
using dwe::app::ModeOptions;
using dwe::app::NewGameModes;
using dwe::app::OwnOptions;
using dwe::app::pinnedUiValue;
using dwe::app::PlayStart;
using dwe::app::UserSettings;
using dwe::game::modes::GameMode;
using dwe::game::modes::ModeCatalog;

namespace {

ModeCatalog shippedModes() {
  dwe::assets::MemoryFileSystem memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
  dwe::assets::DiskFileSystem disk;
  const std::array packs{dwe::assets::PackLocation{.fileSystem = &memory,
                                                   .root = "base",
                                                   .fillsGaps = false,
                                                   .origin = dwe::assets::PackOrigin::Engine},
                         dwe::assets::PackLocation{.fileSystem = &disk,
                                                   .root = DWE_GAME_PACK,
                                                   .fillsGaps = false,
                                                   .origin = dwe::assets::PackOrigin::Engine}};
  auto files = dwe::assets::VirtualFileSystem::mount(packs);
  REQUIRE(files.has_value());
  return ModeCatalog::load(*files);
}

UserSettings everythingOn() {
  UserSettings settings;
  settings.rules.difficulty = "easy";
  settings.rules.rareItems = true;
  settings.app.freeExploration = true;
  settings.tweaks.extraToilets = true;
  settings.tweaks.poopCleanup = true;
  settings.rules.chooseEggAfterLivesLost = true;
  settings.rules.boostedTechniques = true;
  settings.rules.cardShop = true;
  settings.tweaks.skipEvolution = true;
  settings.tweaks.battleSpeed = "fast";
  settings.graphics.smoothMotion = false;
  settings.ui.needBubbleStyle = "thought_cloud";
  settings.ui.islandNature = true;
  settings.rules.roamingRareChance = "percent_50";
  return settings;
}

} // namespace

TEST_CASE("Classic Enhanced fixes the options that change the rules, and keeps the player's own") {
  const ModeCatalog modes = shippedModes();
  const GameMode* classic = modes.find(dwe::game::modes::ClassicMode);
  REQUIRE(classic != nullptr);
  ModeOptions fixed{classic, nullptr};
  CHECK(fixed.pins().size() == 13);
  const UserSettings player = everythingOn();
  const UserSettings played = fixed.over(player);
  CHECK(played.rules.difficulty == "normal");
  CHECK(played.rules.rareItems == false);
  CHECK(played.app.freeExploration == false);
  CHECK(played.tweaks.extraToilets == false);
  CHECK(played.tweaks.poopCleanup == false);
  CHECK(played.rules.chooseEggAfterLivesLost == false);
  CHECK(played.rules.boostedTechniques == false);
  CHECK(played.rules.cardShop == false);
  CHECK(played.rules.battleBits == "x1");
  CHECK(played.rules.fairTrades == false);
  CHECK(played.rules.roamingRareChance == "original");
  CHECK(played.ui.needBubbleStyle == "classic");
  CHECK(played.ui.islandNature == false);
  CHECK(played.tweaks.skipEvolution == true);
  CHECK(played.tweaks.battleSpeed == "fast");
  CHECK(played.graphics.smoothMotion == false);
  CHECK(player.rules.difficulty == "easy");
  CHECK(player.rules.rareItems == true);
}

TEST_CASE("Folder Mode fixes nothing: the game applies the player's settings as they are") {
  const ModeCatalog modes = shippedModes();
  ModeOptions folder{modes.find(dwe::game::modes::FolderMode), nullptr};
  CHECK(folder.pins().empty());
  CHECK_FALSE(folder.fixes("difficulty"));
  const UserSettings played = folder.over(everythingOn());
  CHECK(played.rules.difficulty == "easy");
  CHECK(played.rules.rareItems == true);
  ModeOptions none{nullptr, nullptr};
  CHECK(none.over(everythingOn()).app.freeExploration == true);
}

TEST_CASE("a co-op guest's egg choice follows its own variant, not the host's (#451)") {
  const ModeCatalog modes = shippedModes();
  const GameMode* classic = modes.find(dwe::game::modes::ClassicMode);
  const GameMode* folder = modes.find(dwe::game::modes::FolderMode);
  REQUIRE(classic != nullptr);
  REQUIRE(folder != nullptr);
  ModeOptions hostClassic{classic, nullptr};
  hostClassic.follow(dwe::app::ChooseEggAfterLivesLostSetting, folder);
  CHECK_FALSE(hostClassic.fixes("choose_egg_after_lives_lost"));
  CHECK(hostClassic.over(everythingOn()).rules.chooseEggAfterLivesLost == true);
  CHECK(hostClassic.over(everythingOn()).rules.rareItems == false);
  CHECK(hostClassic.pins().size() == 12);

  ModeOptions hostFolder{folder, nullptr};
  hostFolder.follow(dwe::app::ChooseEggAfterLivesLostSetting, classic);
  CHECK(hostFolder.fixes("choose_egg_after_lives_lost"));
  CHECK(hostFolder.over(everythingOn()).rules.chooseEggAfterLivesLost == false);
  CHECK(hostFolder.over(everythingOn()).rules.rareItems == true);
  CHECK(hostFolder.refuse("choose_egg_after_lives_lost"));

  ModeOptions same{classic, nullptr};
  same.follow(dwe::app::ChooseEggAfterLivesLostSetting, classic);
  CHECK(same.pins().size() == 13);
}

TEST_CASE("a co-op guest plays the options that change the game as the host does") {
  const ModeCatalog modes = shippedModes();
  ModeOptions guest{modes.find(dwe::game::modes::ClassicMode), nullptr};
  const std::vector<dwe::game::modes::OptionPin> host{
      {.option = "boosted_techniques", .value = "true"},
      {.option = "battle_bits", .value = "x5"},
      {.option = "weather_effects", .value = "never"},
      {.option = "map_art", .value = "retail"},
      {.option = "difficulty", .value = "easy"}};
  guest.followHost(host);
  const UserSettings played = guest.over(everythingOn());
  CHECK(played.rules.boostedTechniques == true);
  CHECK(played.rules.battleBits == "x5");
  CHECK(guest.fixes("battle_bits"));
  CHECK_FALSE(guest.fixes("weather_effects"));
  CHECK_FALSE(guest.fixes("map_art"));
  // The guest keeps the drawings it chose, and the story goes by the host's.
  CHECK(guest.storyMapArt({.ui = {.mapArt = "classic"}}) == "retail");
  CHECK(ModeOptions{nullptr, nullptr}.storyMapArt({.ui = {.mapArt = "classic"}}) == "classic");
  CHECK(played.rules.difficulty == "normal");
}

TEST_CASE("the renewed maps are on until the player asks for the original's") {
  CHECK(mapArtOf(std::nullopt) == dwe::assets::MapArt::Retail);
  CHECK(mapArtOf("retail") == dwe::assets::MapArt::Retail);
  CHECK(mapArtOf("classic") == dwe::assets::MapArt::Classic);
}

TEST_CASE("a change of a fixed option is refused; any other goes through") {
  const ModeCatalog modes = shippedModes();
  ModeOptions fixed{modes.find(dwe::game::modes::ClassicMode), nullptr};
  CHECK(fixed.fixes("rare_items"));
  CHECK(fixed.refuse("rare_items"));
  CHECK(fixed.refuse("difficulty"));
  CHECK_FALSE(fixed.refuse("skip_evolution"));
  CHECK_FALSE(fixed.refuse("battle_speed"));
}

TEST_CASE("a pin the player's settings cannot take is left out, the others stay") {
  GameMode mode{.id = "odd",
                .nameKey = "a",
                .descriptionKey = "b",
                .ruleset = "original",
                .rulesets = {"original"},
                .order = 5,
                .options = {{.option = "rare_items", .value = "maybe"},
                            {.option = "extra_toilets", .value = "false"}}};
  ModeOptions fixed{&mode, nullptr};
  CHECK_FALSE(fixed.fixes("rare_items"));
  CHECK(fixed.fixes("extra_toilets"));
  CHECK(fixed.over(everythingOn()).rules.rareItems == true);
  CHECK(fixed.over(everythingOn()).tweaks.extraToilets == false);
}

TEST_CASE("a mode fixes only the options a game applies from its settings") {
  GameMode mode{.id = "odd",
                .nameKey = "a",
                .descriptionKey = "b",
                .ruleset = "original",
                .rulesets = {"original"},
                .order = 5,
                .options = {{.option = "smooth_motion", .value = "false"},
                            {.option = "difficulty", .value = "normal"}}};
  ModeOptions fixed{&mode, nullptr};
  CHECK_FALSE(fixed.fixes("smooth_motion"));
  CHECK(fixed.fixes("difficulty"));
}

TEST_CASE("a new Classic game starts with the original's look, and its player may change it") {
  const ModeCatalog modes = shippedModes();
  const GameMode* classic = modes.find(dwe::game::modes::ClassicMode);
  REQUIRE(classic != nullptr);
  CHECK(classic->start.size() == dwe::app::StartOptions.size());
  OwnOptions options{classic->start, nullptr};
  CHECK(options.pins() == classic->start);
  const UserSettings played = options.over(everythingOn());
  CHECK(mapArtOf(played.ui.mapArt) == dwe::assets::MapArt::Classic);
  CHECK(played.ui.itemArt == "classic");
  CHECK(played.rules.weatherEffects == false);
  CHECK(played.rules.shopJobMode == "original");
  CHECK_FALSE(ModeOptions{classic, nullptr}.fixes("map_art"));

  CHECK(options.keep({.name = "map_art", .value = std::string{"retail"}}));
  CHECK(options.keep({.name = "weather_effects", .value = true}));
  CHECK_FALSE(options.keep({.name = "battle_speed", .value = std::string{"fast"}}));
  const UserSettings changed = options.over({});
  CHECK(changed.ui.mapArt == "retail");
  CHECK(changed.rules.weatherEffects == true);
  CHECK(changed.ui.itemArt == "classic");
  // A save from before the start options keeps none and plays the player's settings.
  CHECK(mapArtOf(OwnOptions{{}, nullptr}.over({}).ui.mapArt) == dwe::assets::MapArt::Retail);
}

TEST_CASE("a co-op host's value goes over the game's own, and the player's come back at the end") {
  const std::vector<dwe::game::modes::OptionPin> own{
      {.option = "weather_effects", .value = "false"},
      {.option = "smooth_motion", .value = "false"}};
  const dwe::app::test::GamePackUi pack{"en"};
  dwe::ui::UiFrame& ui = *pack.ui;
  ui.setSetting("weather_effects", true);
  {
    const OwnOptions kept{own, &ui};
    ModeOptions options{nullptr, &ui};
    CHECK(kept.pins().size() == 1);
    CHECK(std::get<bool>(ui.setting("weather_effects")) == false);
    const std::vector<dwe::game::modes::OptionPin> host{
        {.option = "weather_effects", .value = "true"}};
    options.followHost(host);
    CHECK(options.refuse("weather_effects"));
    CHECK(options.over(kept.over({})).rules.weatherEffects == true);
  }
  CHECK(std::get<bool>(ui.setting("weather_effects")));
}

TEST_CASE("a fixed value is published as the option's own kind") {
  CHECK(std::get<bool>(pinnedUiValue("true")));
  CHECK_FALSE(std::get<bool>(pinnedUiValue("false")));
  CHECK(std::get<double>(pinnedUiValue("3")) == 3.0);
  CHECK(std::get<std::string>(pinnedUiValue("normal")) == "normal");
  CHECK(std::get<std::string>(pinnedUiValue("3x")) == "3x");
}

TEST_CASE("the new game asks Classic Enhanced or Folder Mode; only Folder Mode asks the rules") {
  const NewGameModes modes{shippedModes()};
  CHECK(modes.asks());
  PlayStart classic;
  CHECK(modes.choose("classic", classic) == NewGameModes::Next::Start);
  CHECK(classic.modeId == "classic");
  CHECK(classic.rulesetId == "original");
  PlayStart folder;
  CHECK(modes.choose("folder", folder) == NewGameModes::Next::AskRules);
  CHECK(folder.modeId == "folder");
  CHECK_FALSE(folder.rulesetId.has_value());
}

TEST_CASE("the roaming rares appear 10% of the time by default and as the original in Classic") {
  const ModeCatalog modes = shippedModes();
  const UserSettings fresh;
  ModeOptions folder{modes.find(dwe::game::modes::FolderMode), nullptr};
  const std::string_view folderStep =
      dwe::app::roamingRareStep(folder.over(fresh).rules.roamingRareChance);
  CHECK(folderStep == "percent_10");
  CHECK(dwe::app::roamingRarePercent(folderStep) == 10);
  ModeOptions classic{modes.find(dwe::game::modes::ClassicMode), nullptr};
  CHECK(classic.refuse("roaming_rare_chance"));
  const std::string_view classicStep =
      dwe::app::roamingRareStep(classic.over(fresh).rules.roamingRareChance);
  CHECK(classicStep == "original");
  CHECK_FALSE(dwe::app::roamingRarePercent(classicStep).has_value());
  CHECK(dwe::app::roamingRareStep(std::string{"percent_25"}) == "percent_25");
  CHECK(dwe::app::roamingRarePercent("percent_50") == 50);
  CHECK(dwe::app::roamingRareStep(std::string{"often"}) == "percent_10");
}
