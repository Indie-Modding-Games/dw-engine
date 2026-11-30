#pragma once

#include <cstddef>

namespace dwe::app::touch {

// The touch buttons' pictures, in the order game.cpp loads them (ui/touch/icon_*).
enum class TouchIcon : std::size_t {
  Praise,
  Talk,
  Accept,
  Fish,
  Scold,
  Sleep,
  Items,
  Map,
  Back,
  Player,
  Partner,
};

} // namespace dwe::app::touch
