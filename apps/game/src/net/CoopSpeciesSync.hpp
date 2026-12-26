#pragma once

#include "net/CoopContext.hpp"

namespace dwe::app {

// Installed species in a co-op game that not every player has (docs/architecture/multiplayer.md,
// "Installed species"): one this game lacks is drawn as a stand-in of its stage, and its player's
// partner fights and duels apart until it is a species everybody has.

// Tells the others of this player's partner and, on the host, of its map's wild ones, and shows
// the notices.
void shareCoopSpecies(const CoopContext& context, PlaySession& play);
// The field draws the stand-ins from now on, or no longer.
void drawStandIns(const CoopContext& context, PlaySession& play);
void dropStandIns(PlaySession& play);
// The players whose partner fights apart, for the battles this game runs: the host's, or a map
// lead's, whose own partner goes by the host's id there.
[[nodiscard]] BattlesApart battlesApart(const CoopContext& context, bool leading);

} // namespace dwe::app
