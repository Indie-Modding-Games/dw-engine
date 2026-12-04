#pragma once

#include <cstdint>

namespace dwe::input::touch {

enum class DragStep : std::uint8_t { None, Started, Continued };

} // namespace dwe::input::touch
