#include "GamepadScript.hpp"

#include <dwe/core/log.hpp>

#include <fstream>
#include <sstream>

#include "device_names.hpp"

namespace dwe::app {

namespace {

constexpr int TapFrames = 6;

} // namespace

void GamepadScript::frame() {
  releaseDueTaps();
  for (const std::string& line : newLines()) {
    if (!run(line)) {
      return;
    }
  }
}

void GamepadScript::releaseDueTaps() {
  if (!gamepad_) {
    return;
  }
  for (auto tap = taps_.begin(); tap != taps_.end();) {
    if (--tap->second <= 0) {
      platform_->setVirtualGamepadButton(*gamepad_, tap->first, false);
      tap = taps_.erase(tap);
    } else {
      ++tap;
    }
  }
}

bool GamepadScript::run(const std::string& line) {
  std::istringstream words{line};
  std::string verb;
  std::string name;
  words >> verb >> name;
  if (verb == "attach") {
    attach(name);
    return true;
  }
  if (!gamepad_) {
    attach("generic");
  }
  if (!gamepad_) {
    return false;
  }
  const auto button = gamepadButtonNamed(name);
  if ((verb == "tap" || verb == "press") && button) {
    platform_->setVirtualGamepadButton(*gamepad_, *button, true);
    if (verb == "tap") {
      taps_.emplace_back(*button, TapFrames);
    }
  } else if (verb == "release" && button) {
    platform_->setVirtualGamepadButton(*gamepad_, *button, false);
  } else if (const auto axis = gamepadAxisNamed(name); verb == "axis" && axis) {
    float value = 0.0F;
    words >> value;
    platform_->setVirtualGamepadAxis(*gamepad_, *axis, value);
  } else {
    core::logWarning("ui demo: unknown gamepad command '{}'", line);
  }
  return true;
}

void GamepadScript::attach(std::string_view name) {
  const auto family = gamepadFamilyNamed(name);
  if (!family) {
    core::logWarning("ui demo: unknown gamepad family '{}'", name);
    return;
  }
  if (gamepad_) {
    platform_->detachVirtualGamepad(*gamepad_);
    gamepad_.reset();
    taps_.clear();
  }
  auto gamepad = platform_->attachVirtualGamepad(*family);
  if (!gamepad) {
    core::logError("ui demo: {}", gamepad.error().message);
    return;
  }
  gamepad_ = *gamepad;
  core::logInfo("ui demo: virtual gamepad attached ({})", name);
}

std::vector<std::string> GamepadScript::newLines() {
  std::vector<std::string> lines;
  std::ifstream file{path_};
  if (!file) {
    return lines;
  }
  file.seekg(offset_);
  std::string line;
  while (std::getline(file, line)) {
    if (file.eof()) {
      break; // a line still being written
    }
    offset_ = file.tellg();
    if (!line.empty()) {
      lines.push_back(line);
    }
  }
  return lines;
}

} // namespace dwe::app
