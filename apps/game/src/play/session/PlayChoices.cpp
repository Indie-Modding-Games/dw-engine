#include "play/session/PlayChoices.hpp"

#include <dwe/screens/battle_view.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/cards_adapter.hpp>
#include <dwe/session/evolution_adapter.hpp>
#include <dwe/session/field_facts.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/shop_job_adapter.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/session/story_game_orders.hpp>
#include <dwe/session/story_scenes.hpp>
#include <dwe/ui/ui.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Composition.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "core/settings/UserSettings.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "evolution_notice.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "mode_options.hpp"
#include "play/BattleStart.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettings.hpp"
#include "rule_options.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop_job/job/ShopJobRulesPanel.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app::playing {

namespace {

// The play options' on/off settings (applyPlayOptions), at `fallback` unless chosen.
struct PlayOption {
  std::string_view setting;
  std::optional<bool> UserSettings::* saved;
  bool fallback = false;
};
constexpr std::array PlayOptions{
    PlayOption{.setting = QuickBattleStartSetting, .saved = &UserSettings::quickBattleStart},
    PlayOption{.setting = SkipEvolutionSetting, .saved = &UserSettings::skipEvolution},
    PlayOption{.setting = HoldToCancelEvolutionSetting,
               .saved = &UserSettings::holdToCancelEvolution,
               .fallback = true},
    PlayOption{.setting = EvolutionTimerInfoSetting,
               .saved = &UserSettings::evolutionTimerInfo,
               .fallback = true},
    PlayOption{.setting = ChooseEggAfterLivesLostSetting,
               .saved = &UserSettings::chooseEggAfterLivesLost},
    PlayOption{.setting = RandomEligibleEvolutionSetting,
               .saved = &UserSettings::randomEligibleEvolution},
    PlayOption{.setting = GenerousTalkSetting, .saved = &UserSettings::generousTalk},
    PlayOption{.setting = ExtraToiletsSetting, .saved = &UserSettings::extraToilets},
    PlayOption{
        .setting = PoopCleanupSetting, .saved = &UserSettings::poopCleanup, .fallback = true},
    PlayOption{.setting = AngemonEventZoneSetting,
               .saved = &UserSettings::angemonEventZone,
               .fallback = true},
    PlayOption{
        .setting = WhamonInWaterSetting, .saved = &UserSettings::whamonInWater, .fallback = true},
    PlayOption{.setting = BoostedTechniquesSetting,
               .saved = &UserSettings::boostedTechniques,
               .fallback = true}};

RuleChoices ruleChoicesOf(const UserSettings& settings) {
  const std::string difficulty = settings.difficulty.value_or(std::string{DifficultyNormal});
  return {.difficulty = difficulty == DifficultyEasy || difficulty == DifficultyHard
                            ? difficulty
                            : std::string{DifficultyNormal},
          .chooseEggAfterLivesLost = settings.chooseEggAfterLivesLost.value_or(false),
          .randomEligibleEvolution = settings.randomEligibleEvolution.value_or(false)};
}

} // namespace

UserSettings playSettings(const PlayParts& parts) {
  return parts.core.modeOptions.over(*parts.core.context.userSettings);
}

bool battleSystemSwitchable(const PlayParts& parts) {
  const game::modes::GameMode* mode = modeOf(parts.core.context, *parts.core.game.session);
  return !parts.coop.coopGuest && mode != nullptr && mode->battles.size() > 1;
}

void publishBattleSystem(PlayParts& parts) {
  parts.core.context.ui->setSetting(BattleSystemSetting, parts.core.game.session->battleSystem());
  parts.core.context.ui->setSetting(std::string{OptionsLockedPrefix} +
                                        std::string{BattleSystemSetting},
                                    !playing::battleSystemSwitchable(parts));
}

void applyPlayOptions(PlayParts& parts) {
  const UserSettings settings = playing::playSettings(parts);
  for (const PlayOption& option : PlayOptions) {
    parts.core.context.ui->setSetting(option.setting,
                                      (settings.*option.saved).value_or(option.fallback));
  }
  const RuleChoices rules = ruleChoicesOf(settings);
  parts.core.context.ui->setSetting(DifficultySetting, rules.difficulty);
  const bool shopJobImproved =
      settings.shopJobMode.value_or(std::string{ShopJobImproved}) != ShopJobOriginal;
  parts.core.context.ui->setSetting(
      ShopJobModeSetting, std::string{shopJobImproved ? ShopJobImproved : ShopJobOriginal});
  if (parts.core.game.systems.shopJob != nullptr) {
    parts.core.game.systems.shopJob->setImproved(shopJobImproved);
  }
  if (parts.core.game.systems.scenes != nullptr) {
    parts.core.game.systems.scenes->setImprovement(session::StoryImprovement::AngemonZone,
                                                   settings.angemonEventZone.value_or(true));
    parts.core.game.systems.scenes->setImprovement(session::StoryImprovement::WhamonInWater,
                                                   settings.whamonInWater.value_or(true));
  }
  parts.scenes.battleScreen.options().setQuickStart(settings.quickBattleStart.value_or(false));
  const game::battle::Stance startStance = startStanceOf(settings.battleStartStance);
  parts.core.context.ui->setSetting(BattleStartStanceSetting,
                                    std::string{screens::stanceName(startStance)});
  if (parts.core.game.systems.battle != nullptr) {
    parts.core.game.systems.battle->setBoostedMoves(settings.boostedTechniques.value_or(true));
    parts.core.game.systems.battle->setStartStance(startStance);
  }
  parts.rules.skipEvolution = settings.skipEvolution.value_or(false);
  parts.rules.holdToCancelEvolution = settings.holdToCancelEvolution.value_or(true);
  parts.rules.evolutionTimerInfo = settings.evolutionTimerInfo.value_or(true);
  parts.notices.lifeCheckedHour.reset();
  parts.rules.coopLevel = coopLevelOf(settings.coopDifficulty);
  parts.core.context.ui->setSetting(CoopDifficultySetting,
                                    std::string{coopLevelName(parts.rules.coopLevel)});
  parts.core.scene->field().setGenerousTalk(settings.generousTalk.value_or(false));
  parts.core.scene->field().setExtraToiletsOn(settings.extraToilets.value_or(false));
  parts.core.scene->parts().maps.props.showExtraToilets();
  if (parts.core.game.systems.poopCare != nullptr) {
    const bool wasOn = parts.core.game.systems.poopCare->active();
    parts.core.game.systems.poopCare->setEnabled(settings.poopCleanup.value_or(true));
    if (parts.field.fieldCare != nullptr && !wasOn && parts.core.game.systems.poopCare->active()) {
      parts.field.fieldCare->enterMap(*parts.core.scene);
    }
  }
  const std::string_view roamingRares = roamingRareStep(settings.roamingRareChance);
  parts.core.context.ui->setSetting(RoamingRareChanceSetting, std::string{roamingRares});
  if (parts.core.game.systems.story != nullptr) {
    parts.core.game.systems.story->setRoamingRareChance(roamingRarePercent(roamingRares));
  }
  parts.rules.ruleOptions.choose(rules);
  parts.rules.ruleOptions.keep(parts.core.game.session->rules());
}

void choosePlayOption(PlayParts& parts, std::string_view setting, const ui::UiValue& value) {
  const auto option = std::ranges::find(PlayOptions, setting, &PlayOption::setting);
  if (option == PlayOptions.end()) {
    return;
  }
  if (const bool* on = std::get_if<bool>(&value)) {
    parts.core.context.userSettings->*option->saved = *on;
    if (parts.core.context.settingsFile) {
      saveUserSettings(*parts.core.context.settingsFile, *parts.core.context.userSettings);
    }
  }
  playing::applyPlayOptions(parts);
}

} // namespace dwe::app::playing
