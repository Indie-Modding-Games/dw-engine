#pragma once

namespace dwe::input::touch {

// A finger's position along the scrolling axis and across it, in pixels.
struct DragPoint {
  float along = 0.0F;
  float across = 0.0F;
};

} // namespace dwe::input::touch
