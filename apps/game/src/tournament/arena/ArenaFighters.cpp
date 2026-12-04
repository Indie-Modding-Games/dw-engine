#include "tournament/arena/ArenaFighters.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "battle_motion.hpp"

namespace dwe::app {
namespace {

bool continuesLetter(char c) {
  return (static_cast<unsigned char>(c) & 0xC0U) == 0x80U;
}

// The pose at the end of the run: the clip of its first technique (stats.base.moves[0]).
std::optional<std::uint32_t> poseClipOf(const game::battle::Combatant& fighter) {
  if (!fighter.moves.front()) {
    return std::nullopt;
  }
  const auto& list = fighter.speciesMoves;
  const auto found = std::ranges::find(list, fighter.moves.front());
  if (found == list.end()) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(game::battle::FirstMoveAnimation +
                                    std::distance(list.begin(), found));
}

} // namespace

std::string firstLetters(std::string_view text, std::int32_t count) {
  std::size_t at = 0;
  for (std::int32_t shown = 0; shown < count && at < text.size(); ++shown) {
    ++at;
    while (at < text.size() && continuesLetter(text[at])) {
      ++at;
    }
  }
  return std::string{text.substr(0, at)};
}

std::int32_t letterCount(std::string_view text) {
  return static_cast<std::int32_t>(
      std::ranges::count_if(text, [](char c) { return !continuesLetter(c); }));
}

game::tournament::IntroFighter introFighterOf(const game::battle::Combatant& fighter,
                                              std::string_view name,
                                              game::tournament::ArenaPoint start, std::int32_t yaw,
                                              std::int32_t walkIn,
                                              const assets::ModelData* model) {
  game::tournament::IntroFighter out{.start = start,
                                     .yaw = yaw,
                                     .walkIn = walkIn,
                                     .body = {.height = fighter.height, .radius = fighter.radius},
                                     .nameLength = letterCount(name),
                                     .stats = {fighter.hp, fighter.mp, fighter.stats.offense,
                                               fighter.stats.defense, fighter.stats.speed,
                                               fighter.stats.brain},
                                     .poseClip = poseClipOf(fighter),
                                     .clips = {}};
  if (model != nullptr) {
    out.clips = battleClipsOf(*model);
  }
  return out;
}

bool techniqueStarted(const game::battle::Fighter& fighter, const game::battle::Battle& fight,
                      std::optional<std::int32_t>& last) {
  if (!fighter.attack) {
    last.reset();
    return false;
  }
  const bool started = !last || fighter.attack->frame < *last;
  last = fighter.attack->frame;
  return started && fighter.attack->move != fight.moves().flattenedShot();
}

} // namespace dwe::app
