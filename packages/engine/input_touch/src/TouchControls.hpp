#pragma once

#include <FingerEvent.hpp>
#include <PlatformEvents.hpp>
#include <TouchScene.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "controls/TouchControl.hpp"
#include "controls/TouchLayout.hpp"
#include "controls/TouchPresses.hpp"
#include "controls/TouchStick.hpp"
#include "controls/VirtualStick.hpp"

namespace dwe::input::touch {

// A phone's or tablet's screen as a gamepad of its own (docs/modules/engine/input_touch.md).
// touchPadConnected() (TouchPad.hpp) connects it.
class TouchControls {
public:
  using Haptic = TouchPresses::Haptic;

  explicit TouchControls(Haptic haptic = {}) : presses_(std::move(haptic)) {}

  void layout(float windowWidth, float windowHeight);
  // The area, panel and sizing the controls are laid out for, and where each one sits.
  [[nodiscard]] TouchLayout& frame() { return layout_; }
  [[nodiscard]] const TouchLayout& frame() const { return layout_; }

  void setScene(TouchScene scene);
  [[nodiscard]] const TouchScene& scene() const { return scene_; }

  void handle(const FingerEvent& finger, std::vector<platform::Event>& out);
  void releaseAll(std::vector<platform::Event>& out);
  // The platform makes a mouse of the first finger: its events go while a finger holds a control,
  // and those of a finger on a screen button come in. Once a frame, after the frame's fingers.
  void claimPointer(std::vector<platform::Event>& events);
  [[nodiscard]] bool holdsFinger() const { return presses_.holdsFinger() || stick_.held(); }
  [[nodiscard]] std::vector<std::string> takeCommands() { return presses_.takeCommands(); }
  [[nodiscard]] bool fanOpen() const { return presses_.fan().open(); }

  [[nodiscard]] bool active(const Control& control) const;
  [[nodiscard]] const Stick& stick() const { return stick_.stick(); }
  [[nodiscard]] bool stickShown() const;
  [[nodiscard]] float opacity(std::uint64_t nowMs);

private:
  TouchLayout layout_;
  TouchPresses presses_;
  VirtualStick stick_;
  TouchScene scene_;
  glm::vec2 window_{0.0F};
};

} // namespace dwe::input::touch
