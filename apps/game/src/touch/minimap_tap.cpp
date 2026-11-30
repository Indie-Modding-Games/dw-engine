#include "minimap_tap.hpp"

#include <variant>

#include "../minimap_setting.hpp"
#include "touch_pad_tap.hpp"

namespace dwe::app::touch {

namespace {

constexpr platform::GamepadButton MapButton = platform::GamepadButton::LeftShoulder;

} // namespace

void MinimapTap::handle(const platform::Event& event, const ui::Ui& ui, bool playing,
                        input::InputState& input) {
  if (const auto* moved = std::get_if<platform::MouseMoved>(&event)) {
    pointer_ = glm::vec2{moved->x, moved->y};
  }
  const auto* tap = std::get_if<platform::MouseButtonChanged>(&event);
  if (tap == nullptr || !tap->down || tap->button != platform::MouseButton::Left || !playing ||
      ui.capturesInput()) {
    return;
  }
  const auto minimap = ui.elementRect(HudDocument, MinimapPanel);
  if (minimap && pointer_.x >= minimap->left && pointer_.x <= minimap->right &&
      pointer_.y >= minimap->top && pointer_.y <= minimap->bottom) {
    tapTouchPadButton(input, MapButton);
  }
}

} // namespace dwe::app::touch
