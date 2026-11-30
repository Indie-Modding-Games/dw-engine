#pragma once

#include <dwe/input/touch/ds/ds_layout.hpp>

namespace dwe::input::touch {

// 0 (the game fills the window) or 1 (the DS format) for a hinge at `angle` degrees.
[[nodiscard]] float dsTarget(int width, int height, float angle);
// The layout for a window of this size at this progress (0 gives an inactive one).
[[nodiscard]] DsLayout dsLayout(int width, int height, float progress);

} // namespace dwe::input::touch
