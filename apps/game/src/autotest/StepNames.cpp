#include "autotest/StepNames.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>

namespace dwe::app {
namespace {

// The steps' names in routes, in the order of AutotestStep::Kind.
constexpr std::array<std::string_view, 26> StepNames{
    "wait",          "walk_to",   "menu",         "menu_select",    "expect_setting",
    "screenshot",    "resize",    "fullscreen",   "press",          "release",
    "tap",           "axis",      "click",        "script",         "remember",
    "expect_change", "script_if", "hold",         "when",           "expect_text_fits",
    "expect_clear",  "hover",     "expect_range", "remember_frame", "expect_frame",
    "show"};

} // namespace

std::string_view autotestStepName(AutotestStep::Kind kind) {
  return StepNames.at(static_cast<std::size_t>(kind));
}

std::optional<AutotestStep::Kind> autotestStepKind(std::string_view name) {
  const auto found = std::ranges::find(StepNames, name);
  if (found == StepNames.end()) {
    return std::nullopt;
  }
  return static_cast<AutotestStep::Kind>(std::distance(StepNames.begin(), found));
}

bool isAutotestStepName(std::string_view name) {
  return autotestStepKind(name).has_value();
}

std::string_view autotestDeviceName(AutotestDevice device) {
  switch (device) {
  case AutotestDevice::Keyboard:
    return "keyboard";
  case AutotestDevice::Gamepad:
    return "gamepad";
  case AutotestDevice::Mouse:
    return "mouse";
  }
  return "?";
}

} // namespace dwe::app
