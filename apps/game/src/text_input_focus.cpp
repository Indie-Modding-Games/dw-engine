#include "text_input_focus.hpp"

namespace dwe::app {

void TextInputFocus::noteTouch(const SDL_Event& raw) {
  if (wanted_ && raw.type == SDL_EVENT_FINGER_DOWN && raw.tfinger.y > NameBoxTop &&
      raw.tfinger.y < NameBoxBottom) {
    reopen_ = true;
  }
}

core::Result<void> TextInputFocus::update(platform::Window& window, const ui::Ui& ui,
                                          bool takesText, bool gamepadPlay) {
  wanted_ = takesText && !gamepadPlay;
  if (reopen_ && wanted_) {
    static_cast<void>(window.setTextInput(false));
  }
  reopen_ = false;
  if (wanted_) {
    followField(window, ui);
  } else {
    field_.reset();
  }
  return window.setTextInput(wanted_);
}

void TextInputFocus::followField(platform::Window& window, const ui::UiFrame& ui) {
  const std::optional<ui::UiFrame::Area> field = ui.editingField();
  if (field == field_) {
    return;
  }
  field_ = field;
  if (field) {
    window.setTextInputArea(field->x, field->y, field->width, field->height);
    static_cast<void>(window.setTextInput(false));
  }
}

} // namespace dwe::app
