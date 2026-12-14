#pragma once

#include <FingerEvent.hpp>
#include <TouchControls.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::app::touch {

// The layout editor on the touch pad (apps/docs/modules/engine/input_touch.md, «Layout editor»):
// while it runs the field's buttons all show and a finger drags them instead of pressing them.
class TouchHudEdit {
public:
  explicit TouchHudEdit(input::touch::TouchControls& controls) : controls_{&controls} {}

  void start();
  [[nodiscard]] bool active() const { return active_; }
  // A finger is dragging a control, so the mouse it also moves is not the game's.
  [[nodiscard]] bool dragging() const { return finger_.has_value(); }
  // The window's size this frame; while editing, the picked control shows pressed.
  void frame(glm::vec2 window);
  void finger(const input::touch::FingerEvent& finger);
  void resize(int steps);
  void split();
  void reset();
  // Ends the editor; the layout to save.
  std::optional<std::string> finish();

private:
  void apply();

  input::touch::TouchControls* controls_;
  input::touch::TouchLayoutEditor editor_;
  bool active_ = false;
  std::optional<std::uint64_t> finger_;
  glm::vec2 point_{0.0F};
  glm::vec2 window_{0.0F};
};

} // namespace dwe::app::touch
