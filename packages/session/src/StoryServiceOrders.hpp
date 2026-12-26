#pragma once

#include <GymBrainLearning.hpp>
#include <GymRules.hpp>
#include <PartnerState.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

// The story orders packs add on top of the original's (apps/docs/modding/story.md#service-orders):
// the services a town sells, a forced evolution and a look at the mounted packs.
namespace dwe::session {

namespace story_service_api {
inline constexpr std::string_view TeachBrainsMove = "teach_brains_move";
inline constexpr std::string_view ClearIslandPoop = "clear_island_poop";
inline constexpr std::string_view WindEvolutionCheck = "wind_evolution_check";
inline constexpr std::string_view EvolvePartner = "evolve_partner";
inline constexpr std::string_view PackMounted = "pack_mounted";
inline constexpr std::string_view ShowsFacing = "shows_facing";
} // namespace story_service_api

// What wind_evolution_check did.
enum class EvolutionWind : std::uint8_t { Wound, NoCheckAhead, WouldEndLife };

[[nodiscard]] std::string_view windName(EvolutionWind wind);

// The partner lives the hours left to its next evolution check: they come off its lifetime and add
// to its age and its evolution counter; the clock and the care timers stay. Nothing when it has no
// check ahead (`checkHours` empty or reached, or an evolution held) or when the hours would use up
// its life.
EvolutionWind windToEvolutionCheck(game::partner::PartnerState& partner,
                                   std::optional<std::int32_t> checkHours, bool held);

// The move the brains course would teach next with a certain roll (trn_reward.c: TRN_tryLearnMove
// with a roll of 0): a weight of 0 never teaches. The original's move number.
[[nodiscard]] std::optional<std::int32_t>
brainLessonMove(const game::gym::GymRules& gym, const game::gym::Specials& specials,
                const std::function<bool(std::int32_t)>& learnable);

} // namespace dwe::session
