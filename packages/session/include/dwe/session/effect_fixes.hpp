#pragma once

#include <dwe/assets/effect_script.hpp>

#include <string_view>

// Fixes of the original's effect scripts (apps/docs/architecture/game-variants.md, «Original
// bugs»), applied as readMoveEffect reads them, each only over the exact instructions it was
// written for.
namespace dwe::session {

// The technique whose bomb the original throws a fixed distance ahead.
inline constexpr std::string_view DeadlyBombMove = "deadly_bomb";

// The original's Deadly Bomb lobs its bomb about 1470 ahead whatever the distance, and only from
// frame 77, after the bounces, asks who stands there: the enemy has moved on and it never hits.
// After the MIT-licensed dw1horizon project, the throw's horizontal speed becomes (target - bomb)
// / 12 with the original's upward speed, so the first landing is on the target, and that landing
// starts the hit check at once. A bomb that misses still waits as a mine until frame 700. Returns
// whether the script had the original's throw and landing and now aims.
bool aimDeadlyBomb(assets::EffectScript& script);

} // namespace dwe::session
