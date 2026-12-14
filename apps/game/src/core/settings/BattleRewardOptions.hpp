#pragma once

#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// The battle bits option (apps/docs/modules/game/battle.md, «Battle bits»): a won battle's bits,
// after the ruleset's won_bits, times x1 (the original's), x2, x3 (the default) or x5.
inline constexpr std::string_view BattleBitsSetting = "battle_bits";
inline constexpr std::string_view DefaultBattleBits = "x3";

// The saved choice's multiplier: 3 for nothing saved or an unknown value.
[[nodiscard]] std::int32_t battleBitsMultiplier(const std::optional<std::string>& saved);
// The choice's name as the options page shows it: x3 for nothing saved or an unknown value.
[[nodiscard]] std::string_view battleBitsName(const std::optional<std::string>& saved);

// The options of what a battle pays: the battle bits.
class BattleRewardOptions {
public:
  static constexpr std::string_view Name = "battle_reward_options";
  static constexpr auto routes() {
    using contract::OptionId;
    return routing::commands(routing::on<OptionId::BattleBits>(&BattleRewardOptions::battleBits));
  }

  explicit BattleRewardOptions(const OptionContext& context) : context_{context} {}

  void publish();

private:
  void battleBits(const ui::UiValue& value);

  OptionContext context_;
};

} // namespace dwe::app
