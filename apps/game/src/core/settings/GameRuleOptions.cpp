#include "core/settings/GameRuleOptions.hpp"

#include <dwe/screens/battle_view.hpp>

#include <algorithm>
#include <cmath>
#include <string>

#include "flow/title/TitleOptions.hpp"
#include "gym_batch.hpp"
#include "mode_options.hpp"
#include "rule_options.hpp"
#include "save_indicator.hpp"

namespace dwe::app {

GameRuleOptions::GameRuleOptions(const OptionContext& context)
    : context_{context}, battleSpeed_{context.config.settings, context.config.file} {}

void GameRuleOptions::publish() {
  ui::Ui& ui = context_.ui;
  const UserSettings& settings = context_.config.settings;
  ui.setSetting(BattleSpeedSetting, std::string{battleSpeedName(battleSpeed_.speed())});
  ui.setSetting(GymSessionsSetting, static_cast<double>(gymSessionCount()));
  ui.setSetting(DifficultySetting, settings.difficulty.value_or(std::string{DifficultyNormal}));
  ui.setSetting(ShopJobModeSetting, settings.shopJobMode.value_or(std::string{ShopJobImproved}));
  ui.setSetting(BattleSystemSetting, std::string{game::modes::DefaultBattle});
  ui.setSetting(std::string{OptionsLockedPrefix} + std::string{BattleSystemSetting}, true);
  ui.setSetting(RoamingRareChanceSetting, std::string{roamingRareStep(settings.roamingRareChance)});
  ui.setSetting(BattleStartStanceSetting,
                std::string{screens::stanceName(startStanceOf(settings.battleStartStance))});
  ui.setSetting(AutosaveSetting, settings.autosave.value_or(true));
  publishGameToggles(ui, settings);
}

bool GameRuleOptions::apply(const ui::UiCommand& command) {
  return runRoute(*this, routes(), command);
}

const std::vector<GameRuleOptions::Route>& GameRuleOptions::routes() {
  static const std::vector<Route> table{
      {contract::OptionId::Autosave, &GameRuleOptions::autosave},
      {contract::OptionId::BattleSpeed, &GameRuleOptions::changeBattleSpeed},
      {contract::OptionId::GymSessions, &GameRuleOptions::gymSessions},
      {contract::OptionId::Difficulty, &GameRuleOptions::difficulty},
      {contract::OptionId::ShopJobMode, &GameRuleOptions::shopJobMode},
      {contract::OptionId::BattleSystem, &GameRuleOptions::battleSystem},
      {contract::OptionId::RoamingRareChance, &GameRuleOptions::roamingRareChance},
      {contract::OptionId::BattleStartStance, &GameRuleOptions::battleStartStance},
  };
  return table;
}

void GameRuleOptions::changeBattleSpeed(const ui::UiValue& value) {
  battleSpeed_.change(value);
  context_.ui.setSetting(BattleSpeedSetting, std::string{battleSpeedName(battleSpeed_.speed())});
}

void GameRuleOptions::showBattleFast() {
  if (const bool fast = battleSpeed_.speed() != BattleSpeed::Normal && battleSpeed_.fastSwitched();
      fast != battleFastShown_) {
    context_.ui.setSetting(BattleFastSetting, fast);
    battleFastShown_ = fast;
  }
}

void GameRuleOptions::autosave(const ui::UiValue& value) {
  changeAutosave(value, context_.ui, context_.config.settings, context_.config.file);
}

int GameRuleOptions::gymSessionCount() const {
  return std::clamp(context_.config.settings.gymSessions.value_or(GymSessionsMin), GymSessionsMin,
                    GymSessionsMax);
}

void GameRuleOptions::gymSessions(const ui::UiValue& value) {
  if (const double* number = std::get_if<double>(&value)) {
    context_.config.settings.gymSessions =
        static_cast<int>(std::clamp(std::round(*number), static_cast<double>(GymSessionsMin),
                                    static_cast<double>(GymSessionsMax)));
    context_.keep([this](PlaySession& play) { play.setGymSessions(gymSessionCount()); });
  }
  context_.ui.setSetting(GymSessionsSetting, static_cast<double>(gymSessionCount()));
}

void GameRuleOptions::difficulty(const ui::UiValue& value) {
  if (const std::string* level = textOf(value);
      level != nullptr &&
      (*level == DifficultyNormal || *level == DifficultyEasy || *level == DifficultyHard)) {
    context_.config.settings.difficulty = *level;
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(DifficultySetting, context_.config.settings.difficulty.value_or(
                                                std::string{DifficultyNormal}));
}

void GameRuleOptions::shopJobMode(const ui::UiValue& value) {
  if (const std::string* mode = textOf(value)) {
    changeShopJobMode(*mode);
  }
}

void GameRuleOptions::changeShopJobMode(std::string_view mode) {
  if (mode == ShopJobImproved || mode == ShopJobOriginal) {
    context_.config.settings.shopJobMode = std::string{mode};
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(ShopJobModeSetting, context_.config.settings.shopJobMode.value_or(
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
    context_.config.settings.roamingRareChance = *chance;
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(RoamingRareChanceSetting,
                         std::string{roamingRareStep(context_.config.settings.roamingRareChance)});
}

void GameRuleOptions::battleStartStance(const ui::UiValue& value) {
  if (const std::string* stance = textOf(value);
      stance != nullptr && screens::stanceName(startStanceOf(*stance)) == *stance) {
    context_.config.settings.battleStartStance = *stance;
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  context_.ui.setSetting(
      BattleStartStanceSetting,
      std::string{screens::stanceName(startStanceOf(context_.config.settings.battleStartStance))});
}

} // namespace dwe::app
