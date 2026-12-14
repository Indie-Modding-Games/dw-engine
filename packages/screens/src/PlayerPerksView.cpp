#include <PlayerPerksView.hpp>

#include <algorithm>
#include <cstddef>
#include <format>

namespace dwe::screens {

std::string perkLine(const ruleset::TamerPerkRules& rules, std::int32_t level) {
  const auto found = std::ranges::find(rules.levels, level, &ruleset::PerkLevel::level);
  std::string line;
  if (found == rules.levels.end()) {
    return line;
  }
  for (std::size_t index = 0; index < ruleset::PerkKnobList.size(); ++index) {
    if (found->knobs[index]) {
      line += std::format("{}{}={}", line.empty() ? "" : ",", ruleset::PerkKnobList[index].key,
                          *found->knobs[index]);
    }
  }
  return line;
}

ScreenSettings perkSettings(const ruleset::TamerPerkRules& rules) {
  ScreenSettings settings;
  settings.push_back({.name = std::string{PlayerPerksOnSetting}, .value = !rules.empty()});
  for (std::int32_t level = 1; level <= ruleset::HighestPerkLevel; ++level) {
    settings.push_back({.name = std::format("{}{}", PlayerPerksLevelPrefix, level),
                        .value = perkLine(rules, level)});
  }
  return settings;
}

} // namespace dwe::screens
