#pragma once

#include <cstdint>

namespace dwe::input::touch {

enum class SpeedWindow : std::uint8_t { SinceLastScroll, SinceLastMove };

} // namespace dwe::input::touch
