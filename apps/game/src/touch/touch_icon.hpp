#pragma once

#include <cstddef>

namespace dwe::app::touch {

// The touch buttons' pictures; the first four follow TouchAction (touch_controls_drawer.cpp).
enum class TouchIcon : std::size_t {
  Praise,
  Talk,
  Accept,
  Fish,
  Scold,
  Sleep,
  Items,
  Back,
  Player,
  Partner,
};

} // namespace dwe::app::touch
