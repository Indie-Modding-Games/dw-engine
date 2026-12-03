#pragma once

namespace dwe::input::touch {

// In pixels, from the window's top (apps/docs/modules/engine/input_touch.md, «The DS format»).
struct DsLayout {
  bool active = false;
  // 1 in the DS format proper, less while the hinge is on its way to flat.
  float progress = 0.0F;
  int gameHeight = 0;
  int hingeTop = 0;
  int hingeHeight = 0;
  int panelTop = 0;
  int panelHeight = 0;
};

} // namespace dwe::input::touch
