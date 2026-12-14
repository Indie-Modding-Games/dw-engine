#include "touch_hud/TouchHudEdit.hpp"

#include <PlatformEvents.hpp>

#include <vector>

namespace dwe::app::touch {

void TouchHudEdit::start() {
  if (active_) {
    return;
  }
  std::vector<platform::Event> released;
  controls_->releaseAll(released);
  editor_.start(controls_->frame().tweaks());
  active_ = true;
}

void TouchHudEdit::frame(glm::vec2 window) {
  window_ = window;
  if (!active_) {
    return;
  }
  const auto& picked = editor_.picked();
  for (input::touch::Control& control : controls_->frame().controls()) {
    const auto group = input::touch::groupOf(control.kind);
    control.pressed =
        picked && group == picked->group && (!picked->own || *picked->own == control.kind);
  }
}

void TouchHudEdit::finger(const input::touch::FingerEvent& finger) {
  using input::touch::FingerPhase;
  input::touch::TouchLayout& layout = controls_->frame();
  const glm::vec2 point = finger.at * window_;
  switch (finger.phase) {
  case FingerPhase::Down:
    if (!finger_ &&
        editor_.press(point, layout.shapes(), controls_->stick().center, layout.reach(), window_)) {
      finger_ = finger.id;
      point_ = point;
    }
    break;
  case FingerPhase::Move:
    if (finger_ == finger.id) {
      editor_.drag(point - point_, layout.unit(), window_);
      point_ = point;
      layout.setTweaks(editor_.tweaks());
    }
    break;
  case FingerPhase::Up:
  case FingerPhase::Cancel:
    if (finger_ == finger.id) {
      editor_.release();
      finger_.reset();
    }
    break;
  }
}

void TouchHudEdit::resize(int steps) {
  editor_.resize(steps, window_);
  apply();
}

void TouchHudEdit::split() {
  editor_.toggleSplit(window_);
  apply();
}

void TouchHudEdit::reset() {
  editor_.reset(window_);
  apply();
}

void TouchHudEdit::apply() {
  controls_->frame().setTweaks(editor_.tweaks());
}

std::optional<std::string> TouchHudEdit::finish() {
  if (!active_) {
    return std::nullopt;
  }
  active_ = false;
  finger_.reset();
  for (input::touch::Control& control : controls_->frame().controls()) {
    control.pressed = false;
  }
  return input::touch::tweaksText(editor_.tweaks());
}

} // namespace dwe::app::touch
