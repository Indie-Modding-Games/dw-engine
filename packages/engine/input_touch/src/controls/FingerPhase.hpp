#pragma once

#include <cstdint>

namespace dwe::input::touch {

enum class FingerPhase : std::uint8_t { Down, Move, Up, Cancel };

} // namespace dwe::input::touch
