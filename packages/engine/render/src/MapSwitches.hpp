#pragma once

#include <cstdint>
#include <functional>

namespace dwe::render {

// Whether a trigger of the story is set: what a map in layers has with a `trigger` follows it.
using MapSwitches = std::function<bool(std::int32_t trigger)>;

} // namespace dwe::render
