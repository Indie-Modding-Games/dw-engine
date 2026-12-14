#pragma once

#include <ScreenSettings.hpp>
#include <TamerPerks.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace dwe::screens {

// The player page's Perks tab (apps/docs/architecture/rulesets.md, «Player level perks»): shown
// only when the ruleset has the tamer_perks section; each level from 1 to 10 with the knobs it
// sets, which the document turns into sentences, and the player's level marks those reached.
inline constexpr std::string_view PlayerPerksOnSetting = "player.perks.on";
inline constexpr std::string_view PlayerPerksLevelPrefix = "player.perks.level.";

// The knobs a level sets as "key=value,key=value", in PerkKnobList's order; "" for none.
[[nodiscard]] std::string perkLine(const ruleset::TamerPerkRules& rules, std::int32_t level);

[[nodiscard]] ScreenSettings perkSettings(const ruleset::TamerPerkRules& rules);

} // namespace dwe::screens
