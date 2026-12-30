#include "play/session/PlayChoices.hpp"

#include <BattleAdapter.hpp>
#include <BattleView.hpp>
#include <CardMarket.hpp>
#include <CardsAdapter.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <MedalsAdapter.hpp>
#include <Notebook.hpp>
#include <PlayerToolsAdapter.hpp>
#include <SessionFieldFacts.hpp>
#include <ShopJobAdapter.hpp>
#include <ShopJobRulesPanel.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>
#include <WorldWeather.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Composition.hpp"
#include "ambience/NatureAmbience.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "core/settings/BattleRewardOptions.hpp"
#include "core/settings/NeedBubbleOptions.hpp"
#include "core/settings/StyleOptions.hpp"
#include "core/settings/UserSettings.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "evolution_notice.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "mode_options.hpp"
#include "play/BattleStart.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettings.hpp"
#include "rule_options.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "stream/StreamEffects.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app::playing {

namespace {

// The play options' on/off settings (applyPlayOptions), at `fallback` unless chosen.
struct PlayOption {
  std::string_view setting;
  SettingMember<bool> saved;
  bool fallback = false;
};
constexpr std::array PlayOptions{
    PlayOption{.setting = QuickBattleStartSetting, .saved = &TweakSettings::quickBattleStart},
    PlayOption{.setting = SkipEvolutionSetting, .saved = &TweakSettings::skipEvolution},
    PlayOption{.setting = FastTalliesSetting, .saved = &TweakSettings::fastTallies},
    PlayOption{.setting = FrameTallPartnerSetting, .saved = &TweakSettings::frameTallPartner},
    PlayOption{.setting = AutoPauseSetting, .saved = &TweakSettings::autoPause},
    PlayOption{.setting = WalkAsRookieSetting, .saved = &TweakSettings::walkAsRookie},
    PlayOption{.setting = stream::StreamEffectsSetting, .saved = &TweakSettings::streamEffects},
    PlayOption{.setting = HoldToCancelEvolutionSetting,
               .saved = &TweakSettings::holdToCancelEvolution,
               .fallback = true},
    PlayOption{.setting = EvolutionTimerInfoSetting,
               .saved = &HudSettings::evolutionTimerInfo,
               .fallback = true},
    PlayOption{.setting = ChooseEggAfterLivesLostSetting,
               .saved = &RuleSettings::chooseEggAfterLivesLost},
    PlayOption{.setting = RandomEligibleEvolutionSetting,
               .saved = &RuleSettings::randomEligibleEvolution},
    PlayOption{
        .setting = GenerousTalkSetting, .saved = &TweakSettings::generousTalk, .fallback = true},
    PlayOption{.setting = ExtraToiletsSetting, .saved = &TweakSettings::extraToilets},
    PlayOption{
        .setting = PoopCleanupSetting, .saved = &TweakSettings::poopCleanup, .fallback = true},
    PlayOption{.setting = AngemonEventZoneSetting,
               .saved = &TweakSettings::angemonEventZone,
               .fallback = true},
    PlayOption{
        .setting = WhamonInWaterSetting, .saved = &TweakSettings::whamonInWater, .fallback = true},
    PlayOption{.setting = BoostedTechniquesSetting,
               .saved = &RuleSettings::boostedTechniques,
               .fallback = true},
    PlayOption{
        .setting = WeatherEffectsSetting, .saved = &RuleSettings::weatherEffects, .fallback = true},
    PlayOption{.setting = CardShopSetting, .saved = &RuleSettings::cardShop, .fallback = true},
    PlayOption{
        .setting = NotebookHintsSetting, .saved = &TweakSettings::notebookHints, .fallback = true},
    PlayOption{.setting = FairTradesSetting, .saved = &RuleSettings::fairTrades, .fallback = true},
    PlayOption{.setting = WildEvolutionSetting, .saved = &RuleSettings::wildEvolution},
    PlayOption{.setting = ReduceFlashesSetting, .saved = &UiSettings::reduceFlashes},
    PlayOption{
        .setting = IslandNatureSetting, .saved = &UiSettings::islandNature, .fallback = true}};

void applyIslandNature(const PlayParts& parts, bool on) {
  if (parts.venues.natureAmbience != nullptr) {
    parts.venues.natureAmbience->setIslandMaps(on);
  }
}

// Reduce flashes: the storm's lightning swells softly and the techniques' whole-screen flashes are
// dimmed.
void applyReduceFlashes(PlayParts& parts, bool reduce) {
  FieldParts& field = parts.core.scene->parts();
  field.look.weatherState.reduceFlashes = reduce;
  field.techniques.techniqueEffectsState.reduceFlashes = reduce;
}

RuleChoices ruleChoicesOf(const UserSettings& settings) {
  const std::string difficulty = settings.rules.difficulty.value_or(std::string{DifficultyNormal});
  return {.difficulty = difficulty == DifficultyEasy || difficulty == DifficultyHard
                            ? difficulty
                            : std::string{DifficultyNormal},
          .chooseEggAfterLivesLost = settings.rules.chooseEggAfterLivesLost.value_or(false),
          .randomEligibleEvolution = settings.rules.randomEligibleEvolution.value_or(false),
          .fastTallies = settings.tweaks.fastTallies.value_or(false)};
}

void applyShopJob(PlayParts& parts, const UserSettings& settings) {
  const bool improved =
      settings.rules.shopJobMode.value_or(std::string{ShopJobImproved}) != ShopJobOriginal;
  parts.core.ui.setSetting(ShopJobModeSetting,
                           std::string{improved ? ShopJobImproved : ShopJobOriginal});
  if (parts.core.game.systems.services.shopJob != nullptr) {
    parts.core.game.systems.services.shopJob->setImproved(improved);
  }
}

void applyFairTrades(PlayParts& parts, bool on) {
  if (session::InventoryAdapter* inventory = parts.core.game.systems.raising.inventory;
      inventory != nullptr) {
    if (auto set = inventory->setFairTrades(on); !set) {
      core::logWarning("{}", set.error().message);
    }
  }
}

void applyStoryImprovements(PlayParts& parts, const UserSettings& settings) {
  using enum session::StoryImprovement;
  if (parts.core.game.systems.world.scenes == nullptr) {
    return;
  }
  auto& setup = parts.core.game.systems.world.scenes->setup();
  setup.setImprovement(AngemonZone, settings.tweaks.angemonEventZone.value_or(true));
  setup.setImprovement(WhamonInWater, settings.tweaks.whamonInWater.value_or(true));
  setup.setImprovement(Additions, !keepsOriginalContent(settings));
  const bool renewedMaps =
      mapArtOf(parts.core.modeOptions.storyMapArt(settings)) == assets::MapArt::Retail;
  setup.setImprovement(MapArt, renewedMaps);
  if (parts.core.game.systems.world.notebook != nullptr) {
    parts.core.game.systems.world.notebook->setOptions(
        {.hints = settings.tweaks.notebookHints.value_or(true),
         .additions = !keepsOriginalContent(settings),
         .renewedMaps = renewedMaps});
  }
}

// Publishes the on/off play options; the medals take those switched off.
session::MedalOptions publishOnOff(ui::Ui& ui, const UserSettings& settings) {
  session::MedalOptions medals;
  for (const PlayOption& option : PlayOptions) {
    const bool on = settingIn(settings, option.saved).value_or(option.fallback);
    ui.setSetting(option.setting, on);
    if (!on) {
      medals.off.emplace(option.setting);
    }
  }
  return medals;
}

} // namespace

UserSettings playSettings(const PlayParts& parts) {
  return parts.core.modeOptions.over(parts.core.ownOptions.over(parts.core.userSettings));
}

bool battleSystemSwitchable(const PlayParts& parts) {
  const game::modes::GameMode* mode = modeOf(parts.core.modes, *parts.core.game.session);
  return !parts.coop.coopGuest && mode != nullptr && mode->battles.size() > 1;
}

void publishBattleSystem(PlayParts& parts) {
  parts.core.ui.setSetting(BattleSystemSetting, parts.core.game.session->rules().battleSystem());
  parts.core.ui.setSetting(std::string{OptionsLockedPrefix} + std::string{BattleSystemSetting},
                           !playing::battleSystemSwitchable(parts));
}

void applyPlayOptions(PlayParts& parts) {
  const UserSettings settings = playing::playSettings(parts);
  session::MedalOptions medalOptions = publishOnOff(parts.core.ui, settings);
  const RuleChoices rules = ruleChoicesOf(settings);
  parts.core.ui.setSetting(DifficultySetting, rules.difficulty);
  if (parts.core.game.systems.world.medals != nullptr) {
    medalOptions.difficulty = rules.difficulty;
    parts.core.game.systems.world.medals->setOptions(std::move(medalOptions));
  }
  applyShopJob(parts, settings);
  parts.core.ui.setSetting(NeedBubbleStyleSetting,
                           std::string{needBubbleStyleName(settings.ui.needBubbleStyle)});
  applyStoryImprovements(parts, settings);
  parts.scenes.battleScreen.options().setQuickStart(
      settings.tweaks.quickBattleStart.value_or(false));
  const game::battle::Stance startStance = startStanceOf(settings.rules.battleStartStance);
  parts.core.ui.setSetting(BattleStartStanceSetting, std::string{screens::stanceName(startStance)});
  if (parts.core.game.systems.raising.battle != nullptr) {
    parts.core.game.systems.raising.battle->fighters().setBoostedMoves(
        settings.rules.boostedTechniques.value_or(true));
    parts.core.game.systems.raising.battle->fighters().setStartStance(startStance);
    parts.core.game.systems.raising.battle->fighters().setWildEvolution(
        settings.rules.wildEvolution.value_or(false));
    parts.core.game.systems.raising.battle->fighters().setBitsMultiplier(
        battleBitsMultiplier(settings.rules.battleBits));
  }
  if (parts.core.game.systems.world.climate != nullptr) {
    parts.core.game.systems.world.climate->setEffects(settings.rules.weatherEffects.value_or(true));
  }
  if (parts.core.game.systems.services.cardMarket != nullptr) {
    parts.core.game.systems.services.cardMarket->setEnabled(settings.rules.cardShop.value_or(true));
  }
  applyFairTrades(parts, settings.rules.fairTrades.value_or(true));
  parts.rules.skipEvolution = settings.tweaks.skipEvolution.value_or(false);
  parts.rules.holdToCancelEvolution = settings.tweaks.holdToCancelEvolution.value_or(true);
  parts.rules.evolutionTimerInfo = settings.hud.evolutionTimerInfo.value_or(true);
  parts.notices.lifeCheckedHour.reset();
  parts.rules.coopLevel = coopLevelOf(settings.online.coopDifficulty);
  parts.core.ui.setSetting(CoopDifficultySetting,
                           std::string{coopLevelName(parts.rules.coopLevel)});
  parts.core.scene->field().triggers().talk().setGenerous(
      settings.tweaks.generousTalk.value_or(true));
  parts.core.scene->field().terrain().toilets().setOn(settings.tweaks.extraToilets.value_or(false));
  parts.core.scene->parts().view.camera.setFrameTallPartner(
      settings.tweaks.frameTallPartner.value_or(false));
  parts.field.walkAsRookie.setOn(settings.tweaks.walkAsRookie.value_or(false));
  applyReduceFlashes(parts, settings.ui.reduceFlashes.value_or(false));
  applyIslandNature(parts, settings.ui.islandNature.value_or(true));
  parts.core.scene->parts().maps.mapEntry.setArt(mapArtOf(settings.ui.mapArt));
  parts.core.scene->parts().maps.booths.show();
  if (parts.core.game.systems.raising.poopCare != nullptr) {
    const bool wasOn = parts.core.game.systems.raising.poopCare->active();
    parts.core.game.systems.raising.poopCare->setEnabled(
        settings.tweaks.poopCleanup.value_or(true));
    if (parts.field.fieldCare != nullptr && !wasOn &&
        parts.core.game.systems.raising.poopCare->active()) {
      parts.field.fieldCare->enterMap(*parts.core.scene);
    }
  }
  if (parts.core.game.systems.raising.tools != nullptr) {
    parts.core.game.systems.raising.tools->setOption("poop_cleanup",
                                                     settings.tweaks.poopCleanup.value_or(true));
  }
  const std::string_view roamingRares = roamingRareStep(settings.rules.roamingRareChance);
  parts.core.ui.setSetting(RoamingRareChanceSetting, std::string{roamingRares});
  if (parts.core.game.systems.world.story != nullptr) {
    parts.core.game.systems.world.story->scripts().ports().roaming.setChance(
        roamingRarePercent(roamingRares));
  }
  parts.rules.ruleOptions.choose(rules);
  parts.rules.ruleOptions.keep(parts.core.game.session->rules().store());
}

void choosePlayOption(PlayParts& parts, std::string_view setting, const ui::UiValue& value) {
  const auto option = std::ranges::find(PlayOptions, setting, &PlayOption::setting);
  if (option == PlayOptions.end()) {
    return;
  }
  if (const bool* on = std::get_if<bool>(&value)) {
    settingIn(parts.core.userSettings, option->saved) = *on;
    if (parts.core.settingsFile) {
      saveUserSettings(*parts.core.settingsFile, parts.core.userSettings);
    }
  }
  playing::applyPlayOptions(parts);
}

} // namespace dwe::app::playing
