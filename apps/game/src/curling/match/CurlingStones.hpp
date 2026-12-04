#pragma once

#include <dwe/game/curling/curling.hpp>

#include <glm/vec3.hpp>

#include <cstdint>

namespace dwe::app {

class FieldFeature;

// frzl17's NPCs (script 131): the opponent the story spawns has script id 5, both of them.
inline constexpr std::int32_t CurlingOpponentScriptId = 5;
// KAR_renderScene: a stone in a hand is the hand's node (the player's 9, the second opponent's 4)
// plus 0x78 down; the first opponent's stands 0x50 to its left on the ground (the match places it).
inline constexpr std::uint32_t CurlingPlayerHandNode = 9;
inline constexpr std::uint32_t CurlingSecondOpponentHandNode = 4;

// A point of the rink (the match keeps the original's axes: Z into the screen) on the world's
// ground.
[[nodiscard]] glm::vec3 curlingWorldPoint(std::int32_t x, std::int32_t z, float ground);

// KAR_renderScene: the stones (on the ice, in a hand or in the racks) and KAR_renderAimArrow's
// arrow; a null match clears them.
void showCurlingStones(FieldFeature& scene, const game::curling::Match* match);
void clearCurlingStones(FieldFeature& scene);

} // namespace dwe::app
