#pragma once

#include <dwe/core/math.hpp>
#include <dwe/input/touch/controls/control.hpp>
#include <dwe/input/touch/controls/control_shape.hpp>
#include <dwe/input/touch/controls/finger_event.hpp>
#include <dwe/input/touch/controls/hub_fan.hpp>
#include <dwe/input/touch/controls/idle_fade.hpp>
#include <dwe/input/touch/controls/stick.hpp>
#include <dwe/input/touch/controls/touch_action.hpp>
#include <dwe/input/touch/controls/virtual_stick.hpp>
#include <dwe/platform/events.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace dwe::input::touch {

// A phone's or tablet's screen as a gamepad of its own (apps/docs/modules/engine/input_touch.md).
class TouchControls {
public:
  using Haptic = std::function<void()>;

  TouchControls() = default;
  explicit TouchControls(Haptic haptic) : haptic_(std::move(haptic)) {}

  [[nodiscard]] static platform::Event connected();

  void layout(float windowWidth, float windowHeight);
  // The part of the window the buttons live in (x, y, width, height); empty = the whole window.
  void setArea(glm::vec4 area) { area_ = area; }
  void setScale(float scale) { scale_ = scale; }
  void setOpacityScale(float opacity) { opacityScale_ = opacity; }

  void handle(const FingerEvent& finger, std::vector<platform::Event>& out);
  void releaseAll(std::vector<platform::Event>& out);
  [[nodiscard]] bool holdsFinger() const { return !fingers_.empty() || stick_.held(); }

  [[nodiscard]] const Stick& stick() const { return stick_.stick(); }
  [[nodiscard]] bool stickShown() const;
  [[nodiscard]] const std::vector<Control>& controls() const { return controls_; }
  [[nodiscard]] bool active(const Control& control) const;
  [[nodiscard]] float reach() const { return reach_; }
  [[nodiscard]] float opacity(std::uint64_t nowMs);

  void setAction(TouchAction action);
  [[nodiscard]] TouchAction action() const { return action_; }
  void setCareShown(bool shown);
  [[nodiscard]] bool careShown() const { return careShown_; }
  [[nodiscard]] std::vector<std::string> takeCommands() { return std::exchange(commands_, {}); }
  void setMenuActions(std::vector<platform::GamepadButton> actions);
  [[nodiscard]] const std::vector<platform::GamepadButton>& menuActions() const {
    return menuActions_;
  }
  void setMenuOpen(bool open) { menuOpen_ = open; }
  [[nodiscard]] bool menuOpen() const { return menuOpen_; }
  void setBattle(bool battle) { battle_ = battle; }
  void setPanelMenu(bool open) { panelMenu_ = open; }
  [[nodiscard]] bool panelMenu() const { return panelMenu_; }
  void setPanelHome(bool shown) { panelHome_ = shown; }
  [[nodiscard]] bool fanOpen() const { return fan_.open(); }

private:
  [[nodiscard]] bool inPanel() const { return area_.z > 0.0F && area_.w > 0.0F; }
  void forgetLayout() { width_ = 0.0F; }
  void refreshPlacement();
  [[nodiscard]] std::optional<std::size_t> controlAt(glm::vec2 point) const;
  [[nodiscard]] bool startsStick(glm::vec2 point) const;
  void refreshPresses(std::vector<platform::Event>& out);
  void setPressed(std::size_t index, bool down, std::vector<platform::Event>& out);
  void pressHub(bool down, std::vector<platform::Event>& out);
  void pressBack(bool down, std::vector<platform::Event>& out);
  void pressMenuAction(Control& control, bool down, std::vector<platform::Event>& out);
  void releaseStick(std::vector<platform::Event>& out);

  Haptic haptic_;
  TouchAction action_ = TouchAction::Praise;
  std::vector<std::string> commands_;
  bool careShown_ = false;
  bool battle_ = false;
  bool panelMenu_ = false;
  bool panelHome_ = false;
  bool menuOpen_ = false;
  HubFan fan_;
  std::vector<platform::GamepadButton> menuActions_;
  IdleFade fade_;
  bool touched_ = false;

  glm::vec4 area_{0.0F};
  glm::vec4 laidArea_{0.0F};
  float scale_ = 1.0F;
  float laidScale_ = 1.0F;
  float opacityScale_ = 1.0F;
  float windowWidth_ = 0.0F;
  float windowHeight_ = 0.0F;
  float width_ = 0.0F;
  float height_ = 0.0F;
  float reach_ = 0.0F;
  std::vector<ControlShape> shapes_;
  std::vector<Control> controls_;
  std::unordered_map<std::uint64_t, std::size_t> fingers_;
  VirtualStick stick_;
};

} // namespace dwe::input::touch
