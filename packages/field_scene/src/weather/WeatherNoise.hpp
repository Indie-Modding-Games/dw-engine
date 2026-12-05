#pragma once

#include <cstdint>

namespace dwe::app {

// A number from 0 to 1 for a particle, a cycle of it and one of its properties.
[[nodiscard]] float weatherNoise(std::uint64_t particle, std::uint64_t cycle,
                                 std::uint64_t property);

} // namespace dwe::app
