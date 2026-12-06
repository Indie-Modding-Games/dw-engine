#pragma once

#include <CoreMath.hpp>
#include <TouchScene.hpp>

#include <optional>
#include <vector>

#include "controls/ControlShape.hpp"
#include "controls/TouchControl.hpp"
#include "controls/TouchPlacement.hpp"
#include "controls/layout_frame.hpp"

namespace dwe::input::touch {

// Where each control sits: laid out for the window (or the panel's area) and the scale, then
// moved between the field's and the menu's places.
class TouchLayout {
public:
  // The part of the window the buttons live in (x, y, width, height); empty = the whole window.
  void setArea(glm::vec4 area) { area_ = area; }
  void setPanel(TouchPanel panel) { panel_ = panel; }
  void setSizing(TouchSizing sizing) { sizing_ = sizing; }
  [[nodiscard]] const TouchPanel& panel() const { return panel_; }
  [[nodiscard]] float opacityScale() const { return sizing_.opacity; }

  // Lays the controls out again when the window, the area or the scale changed: the frame it used.
  [[nodiscard]] std::optional<LayoutFrame> fit(float windowWidth, float windowHeight);
  void place(Placement mode);
  // The next fit lays the controls out again.
  void forget() { laid_.width = 0.0F; }

  [[nodiscard]] bool inPanel() const { return area_.z > 0.0F && area_.w > 0.0F; }
  [[nodiscard]] bool startsStick(glm::vec2 point, bool menuOpen) const;
  // How far around a control a finger still presses it.
  [[nodiscard]] float reach() const { return reach_; }
  [[nodiscard]] const std::vector<Control>& controls() const { return controls_; }
  [[nodiscard]] std::vector<Control>& controls() { return controls_; }

private:
  // What the controls were last laid out for.
  struct Laid {
    glm::vec4 area{0.0F};
    float scale = 1.0F;
    float width = 0.0F;
    float height = 0.0F;
  };

  glm::vec4 area_{0.0F};
  TouchPanel panel_;
  TouchSizing sizing_;
  Laid laid_;
  float reach_ = 0.0F;
  std::vector<ControlShape> shapes_;
  std::vector<Control> controls_;
};

} // namespace dwe::input::touch
