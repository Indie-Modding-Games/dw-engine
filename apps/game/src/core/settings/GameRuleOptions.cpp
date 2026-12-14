#include "core/settings/GameRuleOptions.hpp"

#include <BattleView.hpp>

#include <algorithm>
#include <cmath>
#include <string>

#include "flow/title/TitleOptions.hpp"
#include "gym_batch.hpp"
#include "mode_options.hpp"
#include "rule_options.hpp"
#include "save_indicator.hpp"

namespace dwe::app {
namespace {

int gymSessionCount(const OptionContext& context) {
  return std::clamp(context.config.settings.tweaks.gymSessions.value_or(GymSessionsMin),
                    GymSessionsMin, GymSessionsMax);
}

} // namespace

GameRuleOptions::GameRuleOptions(const OptionContext& context)
    : context_{context}, speeds_{.battle = {context.config.settings, context.config.file},
                                 .game = {context.config.settings, context.config.file}} {}

void GameRuleOptions::publish() {
  ui::Ui& ui = context_.ui;
  const UserSettings& settings = context_.config.settings;
  ui.setSetting(BattleSpeedSetting, std::string{battleSpeedName(speeds_.battle.speed())});
  ui.setSetting(GameSpeedSetting, std::string{gameSpeedName(speeds_.game.speed())});
  ui.setSetting(GymSessionsSetting, static_cast<double>(gymSessionCount(context_)));
  ui.setSetting(DifficultySetting,
                settings.rules.difficulty.value_or(std::string{DifficultyNormal}));
  ui.setSetting(ShopJobModeSetting,
                settings.rules.shopJobMode.value_or(std::string{ShopJobImproved}));
  ui.setSetting(BattleSystemSetting, std::string{game::modes::DefaultBattle});
  ui.setSetting(std::string{OptionsLockedPrefix} + std::string{BattleSystemSetting}, true);
  ui.setSetting(RoamingRareChanceSetting,
                std::string{roamingRareStep(settings.rules.roamingRareChance)});
  ui.setSetting(BattleStartStanceSetting,
                std::string{screens::stanceName(startStanceOf(settings.rules.battleStartStance))});
  ui.setSetting(AutosaveSetting, settings.rules.autosave.value_or(true));
  publishGameToggles(ui, settings);
}

void GameRuleOptions::changeBattleSpeed(const ui::UiValue& value) {
  speeds_.battle.change(value);
  context_.ui.setSetting(BattleSpeedSetting, std::string{battleSpeedName(speeds_.battle.speed())});
}

void GameRuleOptions::changeGameSpeed(const ui::UiValue& value) {
  speeds_.game.change(value);
  context_.ui.setSetting(GameSpeedSetting, std::string{gameSpeedName(speeds_.game.speed())});
}

void GameRuleOptions::showBattleFast() {
  if (const bool fast =
          speeds_.battle.speed() != BattleSpeed::Normal && speeds_.battle.fastSwitched();
      fast != battleFastShown_) {
    context_.ui.setSetting(BattleFastSetting, fast);
    battleFastShown_ = fast;
  }
}

void GameRuleOptions::autosave(const ui::UiValue& value) {
  const std::optional<bool> autosave =
      changeAutosave(value, context_.ui, context_.config.settings, context_.config.file);
  if (PlaySession* play = context_.flow.playing(); play != nullptr && autosave) {
    play->setAutosaveEnabled(*autosave);
  }
}

void GameRuleOptions::gymSessions(const ui::UiValue& value) {
  if (const double* number = std::get_if<double>(&value)) {
    context_.config.settings.tweaks.gymSessions =
        static_cast<int>(std::clamp(std::round(*number), static_cast<double>(GymSessionsMin),
                                    static_cast<double>(GymSessionsMax)));
    context_.keep([this](PlaySession& play) { play.setGymSessions(gymSessionCount(context_)); });
  }
  context_.ui.setSetting(GymSessionsSetting, static_cast<double>(gymSessionCount(context_)));
}

void GameRuleOptions::difficulty(const ui::UiValue& value) {
  if (const std::string* level = textOf(value);
      level != nullptr &&
      (*level == DifficultyNormal || *level == DifficultyEasy || *level == DifficultyHard)) {
    context_.config.settings.rules.difficulty = *level;
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(DifficultySetting, context_.config.settings.rules.difficulty.value_or(
                                                std::string{DifficultyNormal}));
}

void GameRuleOptions::shopJobMode(const ui::UiValue& value) {
  if (const std::string* mode = textOf(value)) {
    changeShopJobMode(*mode);
  }
}

void GameRuleOptions::changeShopJobMode(std::string_view mode) {
  if (mode == ShopJobImproved || mode == ShopJobOriginal) {
    context_.config.settings.rules.shopJobMode = std::string{mode};
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(ShopJobModeSetting, context_.config.settings.rules.shopJobMode.value_or(
                                                 std::string{ShopJobImproved}));
}

void GameRuleOptions::battleSystem(const ui::UiValue& value) {
  const std::string* name = textOf(value);
  if (PlaySession* play = context_.flow.playing(); play != nullptr && name != nullptr) {
    play->changeBattleSystem(*name);
  }
}

void GameRuleOptions::roamingRareChance(const ui::UiValue& value) {
  if (const std::string* chance = textOf(value);
      chance != nullptr && roamingRareStep(*chance) == *chance) {
    context_.config.settings.rules.roamingRareChance = *chance;
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(
      RoamingRareChanceSetting,
      std::string{roamingRareStep(context_.config.settings.rules.roamingRareChance)});
}

void GameRuleOptions::battleStartStance(const ui::UiValue& value) {
  if (const std::string* stance = textOf(value);
      stance != nullptr && screens::stanceName(startStanceOf(*stance)) == *stance) {
    context_.config.settings.rules.battleStartStance = *stance;
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(BattleStartStanceSetting,
                         std::string{screens::stanceName(
                             startStanceOf(context_.config.settings.rules.battleStartStance))});
}

} // namespace dwe::app
