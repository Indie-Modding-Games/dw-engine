#include "core/settings/BattleRewardOptions.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace dwe::app {
namespace {

constexpr std::array<std::pair<std::string_view, std::int32_t>, 4> BattleBitsChoices{
    {{"x1", 1}, {"x2", 2}, {"x3", 3}, {"x5", 5}}};

const std::pair<std::string_view, std::int32_t>&
battleBitsChoice(const std::optional<std::string>& saved) {
  const auto* found = std::ranges::find_if(
      BattleBitsChoices, [&saved](const auto& choice) { return saved && choice.first == *saved; });
  return found != BattleBitsChoices.end()
             ? *found
             : *std::ranges::find(BattleBitsChoices, DefaultBattleBits,
                                  &std::pair<std::string_view, std::int32_t>::first);
}

} // namespace

std::int32_t battleBitsMultiplier(const std::optional<std::string>& saved) {
  return battleBitsChoice(saved).second;
}

std::string_view battleBitsName(const std::optional<std::string>& saved) {
  return battleBitsChoice(saved).first;
}

void BattleRewardOptions::publish() {
  context_.ui.setSetting(BattleBitsSetting,
                         std::string{battleBitsName(context_.config.settings.rules.battleBits)});
}

void BattleRewardOptions::battleBits(const ui::UiValue& value) {
  if (const std::string* name = textOf(value); name != nullptr && battleBitsName(*name) == *name) {
    context_.config.settings.rules.battleBits = *name;
    context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
  }
  publish();
}

} // namespace dwe::app
