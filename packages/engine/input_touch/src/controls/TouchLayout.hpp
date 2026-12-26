#pragma once

#include <CoreMath.hpp>
#include <TouchScene.hpp>

#include <optional>
#include <vector>

#include "controls/ControlShape.hpp"
#include "controls/TouchControl.hpp"
#include "controls/TouchLayoutTweaks.hpp"
#include "controls/TouchPlacement.hpp"
#include "controls/layout_frame.hpp"

namespace dwe::input::touch {

// Where each control sits: laid out for the window (or the panel's area) and the scale, then
// moved between the field's and the menu's places.
class TouchLayout {
public:
  // The part of the window the buttons live in (x, y, width, height); empty = the whole window.
  // The insets are how far the window's cut-outs and system bars reach in from each side (left,
  // top, right, bottom): no control goes under them.
  void setArea(glm::vec4 area, glm::vec4 insets = glm::vec4{0.0F}) {
    in_.area = area;
    in_.insets = insets;
  }
  void setPanel(TouchPanel panel) { in_.panel = panel; }
  void setSizing(TouchSizing sizing) { in_.sizing = sizing; }
  // The player's own layout (TouchLayoutTweaks), from the next fit.
  void setTweaks(const TouchLayoutTweaks& tweaks) {
    in_.tweaks = tweaks;
    forget();
  }
  [[nodiscard]] const TouchLayoutTweaks& tweaks() const { return in_.tweaks; }
  // The shapes as laid out last, the player's layout applied, and the unit they used.
  [[nodiscard]] const std::vector<ControlShape>& shapes() const { return laid_.shapes; }
  [[nodiscard]] float unit() const { return laid_.unit; }
  [[nodiscard]] const TouchPanel& panel() const { return in_.panel; }
  [[nodiscard]] float opacityScale() const { return in_.sizing.opacity; }

  // Lays the controls out again when the window, the area or the scale changed: the frame it used.
  [[nodiscard]] std::optional<LayoutFrame> fit(float windowWidth, float windowHeight);
  void place(Placement mode);
  // The next fit lays the controls out again.
  void forget() { laid_.area = glm::vec4{0.0F}; }

  [[nodiscard]] bool inPanel() const { return in_.area.z > 0.0F && in_.area.w > 0.0F; }
  [[nodiscard]] bool startsStick(glm::vec2 point, bool menuOpen) const;
  // How far around a control a finger still presses it.
  [[nodiscard]] float reach() const { return laid_.reach; }
  [[nodiscard]] const std::vector<Control>& controls() const { return controls_; }
  [[nodiscard]] std::vector<Control>& controls() { return controls_; }

private:
  // What the controls were last laid out for.
  struct Laid {
    glm::vec4 area{0.0F};
    float scale = 1.0F;
    float unit = 0.0F;
    float reach = 0.0F;
    std::vector<ControlShape> shapes;
  };

  struct Inputs {
    glm::vec4 area{0.0F};
    glm::vec4 insets{0.0F};
    TouchPanel panel;
    TouchSizing sizing;
    TouchLayoutTweaks tweaks;
  };
  Inputs in_;
  Laid laid_;
  std::vector<Control> controls_;
};

} // namespace dwe::input::touch
