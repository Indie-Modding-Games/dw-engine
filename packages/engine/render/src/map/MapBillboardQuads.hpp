#pragma once

#include <MapBillboards.hpp>
#include <MapCamera.hpp>

#include <map/MapQuads.hpp>

namespace dwe::render {

// Adds a billboard's quads (and runs) as `camera` sees it; nothing for an unknown texture.
void addBillboard(MapQuads& quads, const MapBillboards& billboards, const MapBillboard& billboard,
                  const MapCamera& camera);

} // namespace dwe::render
