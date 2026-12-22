#pragma once

namespace dwe::assets {

// The version of what dwx extract and dwx cook-pak write from a disc (the base pack). dwx names its
// dev cache's entries with it, and the game reads the player's disc again when its installed
// content was written by another version (content::installIsOutdated). Bump it whenever the base
// pack written from the same disc changes, loose or cooked: dwx's fingerprint test fails until it
// is bumped for the loose one (apps/docs/modules/apps/dwx.md).
inline constexpr int ExtractorVersion = 18;

} // namespace dwe::assets
