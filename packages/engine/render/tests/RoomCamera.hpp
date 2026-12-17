#pragma once

#include <MapCamera.hpp>

namespace dwe::render::testing {

// A real camera from the extracted maps: a small room.
inline const OriginalMapCamera roomCamera{
    .viewpoint = {-650, -800, -1400}, .reference = {0, 0, 0}, .projection = 686, .tiles = {5, 3}};

} // namespace dwe::render::testing
