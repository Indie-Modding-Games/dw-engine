#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include "battle_speed.hpp"
#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// The options of how the game plays: the battles' speed and system, autosave, the gym's sessions,
// the difficulty, the shop job's mode, the roaming rare chance and the battle's starting stance.
class GameRuleOptions {
public:
  explicit GameRuleOptions(const OptionContext& context);

  void publish();
  bool apply(const ui::UiCommand& command);

  [[nodiscard]] BattleSpeedChanger& battleSpeed() { return battleSpeed_; }
  void changeBattleSpeed(const ui::UiValue& value);
  // The shop job's mode (play/session/PlaySession.hpp): improved or original; anything else changes
  // nothing.
  void changeShopJobMode(std::string_view mode);
  // The battle document's x2 plate, while x2 is switched on.
  void showBattleFast();

private:
  using Handler = void (GameRuleOptions::*)(const ui::UiValue&);
  struct Route {
    contract::OptionId option;
    Handler handler;
  };

  void autosave(const ui::UiValue& value);
  void gymSessions(const ui::UiValue& value);
  void difficulty(const ui::UiValue& value);
  void shopJobMode(const ui::UiValue& value);
  void battleSystem(const ui::UiValue& value);
  void roamingRareChance(const ui::UiValue& value);
  void battleStartStance(const ui::UiValue& value);
  [[nodiscard]] int gymSessionCount() const;
  [[nodiscard]] static const std::vector<Route>& routes();

  OptionContext context_;
  BattleSpeedChanger battleSpeed_;
  std::optional<bool> battleFastShown_;
};

} // namespace dwe::app
