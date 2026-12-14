#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <optional>
#include <string_view>

#include "GameSpeed.hpp"
#include "battle_speed.hpp"
#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// The options of how the game plays: the game's and the battles' speed and system, autosave, the
// gym's sessions, the difficulty, the shop job's mode, the roaming rare chance and the battle's
// starting stance.
class GameRuleOptions {
public:
  static constexpr std::string_view Name = "game_rule_options";
  static constexpr auto routes() {
    using contract::OptionId;
    using S = GameRuleOptions;
    return routing::commands(routing::on<OptionId::Autosave>(&S::autosave),
                             routing::on<OptionId::BattleSpeed>(&S::changeBattleSpeed),
                             routing::on<OptionId::GameSpeed>(&S::changeGameSpeed),
                             routing::on<OptionId::GymSessions>(&S::gymSessions),
                             routing::on<OptionId::Difficulty>(&S::difficulty),
                             routing::on<OptionId::ShopJobMode>(&S::shopJobMode),
                             routing::on<OptionId::BattleSystem>(&S::battleSystem),
                             routing::on<OptionId::RoamingRareChance>(&S::roamingRareChance),
                             routing::on<OptionId::BattleStartStance>(&S::battleStartStance));
  }

  explicit GameRuleOptions(const OptionContext& context);

  void publish();

  [[nodiscard]] BattleSpeedChanger& battleSpeed() { return speeds_.battle; }
  void changeBattleSpeed(const ui::UiValue& value);
  [[nodiscard]] const GameSpeedChanger& gameSpeed() const { return speeds_.game; }
  void changeGameSpeed(const ui::UiValue& value);
  // The shop job's mode (play/session/PlaySession.hpp): improved or original; anything else changes
  // nothing.
  void changeShopJobMode(std::string_view mode);
  // The battle document's x2 plate, while x2 is switched on.
  void showBattleFast();

private:
  void autosave(const ui::UiValue& value);
  void gymSessions(const ui::UiValue& value);
  void difficulty(const ui::UiValue& value);
  void shopJobMode(const ui::UiValue& value);
  void battleSystem(const ui::UiValue& value);
  void roamingRareChance(const ui::UiValue& value);
  void battleStartStance(const ui::UiValue& value);

  OptionContext context_;
  struct Speeds {
    BattleSpeedChanger battle;
    GameSpeedChanger game;
  } speeds_;
  std::optional<bool> battleFastShown_;
};

} // namespace dwe::app
