#pragma once

#include <dwe/input/input_state.hpp>
#include <dwe/platform/events.hpp>
#include <dwe/ui/ui.hpp>

#include <glm/vec2.hpp>

namespace dwe::app::touch {

// A touch (or a click) on the HUD's minimap opens the island map, as the map key does: no touch
// format has a map button.
class MinimapTap {
public:
  void handle(const platform::Event& event, const ui::Ui& ui, bool playing,
              input::InputState& input);

private:
  glm::vec2 pointer_{0.0F};
};

} // namespace dwe::app::touch
