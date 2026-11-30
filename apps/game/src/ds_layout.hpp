#pragma once

namespace dwe::app {

// The DS format: a foldable half open (its hinge between 30° and 155°, up to 160° once in it) with
// its big screen upright (a wide screen is split by the crease into two halves). The game takes the
// top half; the bottom one is the companion panel and the touch buttons; a strip over the crease is
// the hinge (drawn by the panel's drawer).
struct DsLayout {
  bool active = false;
  // 1 in the DS format proper, less while the hinge is on its way to flat (the halves close up as
  // it opens).
  float progress = 0.0F;
  // In pixels, from the window's top: the game's rows, the hinge strip and the panel's rows.
  int gameHeight = 0;
  int hingeTop = 0;
  int hingeHeight = 0;
  int panelTop = 0;
  int panelHeight = 0;
};

// With a menu open in the panel, the bottom fraction of the panel stays free of it: the stick and
// the contextual buttons live there, so the partner keeps walking on the game's half while the menu
// is read.
inline constexpr float MenuBandFraction = 0.40F;

// The fold's angle in degrees (180 flat, 0 shut), or -1 when the device has no hinge sensor (or off
// Android).
[[nodiscard]] float foldAngle();

// The battery's charge in percent, plus 1000 while it charges; -1 when unknown (or off Android).
[[nodiscard]] int batteryState();

// How many times the phone has been shaken since the app started (Android's accelerometer); 0
// elsewhere. A battle's finisher counts each new shake as a press of L1/R1.
[[nodiscard]] int deviceShakeCount();

// How far the hinge asks for the DS format, 0 (flat or 150° or more: the game fills the window) to
// 1 (120° or less); in between the panel closes up as the hinge opens. 0 too for a window that is
// not a foldable's big screen held upright.
[[nodiscard]] float dsTarget(int width, int height, float angle);

// The layout for a window of this size at this progress (0 gives an inactive one).
[[nodiscard]] DsLayout dsLayout(int width, int height, float progress);

} // namespace dwe::app
