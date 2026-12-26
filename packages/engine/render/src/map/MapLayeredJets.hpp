#pragma once

#include <CoreMath.hpp>
#include <MapJet.hpp>

#include <map/MapLayeredPoints.hpp>

#include <vector>

namespace dwe::render {

// Adds the water of a jet after `seconds`, the same for everybody at the same time: threads that
// waver, loose drops, and where they land rings and splashes that stay round the ring.
void addJet(std::vector<LayeredPoint>& water, const assets::MapJet& jet, double seconds);

// How far its water goes out of a box, in background pixels.
[[nodiscard]] float reachOf(const assets::MapJet& jet, glm::vec2 first, glm::vec2 last);

} // namespace dwe::render
