#pragma once

#include <dwe/platform/platform.hpp>

#include <filesystem>
#include <ios>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

// Drives a virtual gamepad from the lines appended to a file. "attach <family>" plugs a gamepad of
// that family (gamepadFamilyNamed, "generic" among them), replacing the last one; "tap
// <button>" presses a button for a few frames; "press <button>" and "release <button>" hold and let
// go; "axis <axis> <-1..1>" moves an axis. Buttons: south, east, west, north, back, guide, start,
// left_stick, right_stick, left_shoulder, right_shoulder, dpad_up, dpad_down, dpad_left,
// dpad_right. Axes: left_x, left_y, right_x, right_y, left_trigger, right_trigger.
class GamepadScript {
public:
  // The platform must outlive this object.
  GamepadScript(platform::Platform& platform, std::filesystem::path path)
      : platform_{&platform}, path_{std::move(path)} {}

  // Runs the lines added since the last frame and releases taps that are due.
  void frame();

private:
  void releaseDueTaps();
  // False when no gamepad could be attached: the lines after it wait.
  bool run(const std::string& line);
  void attach(std::string_view name);
  std::vector<std::string> newLines();

  platform::Platform* platform_;
  std::filesystem::path path_;
  std::streamoff offset_ = 0;
  std::optional<platform::GamepadId> gamepad_;
  std::vector<std::pair<platform::GamepadButton, int>> taps_;
};

} // namespace dwe::app
