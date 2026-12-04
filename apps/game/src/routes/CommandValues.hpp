#pragma once

#include <dwe/ui/ui.hpp>

#include <optional>
#include <string>
#include <variant>

namespace dwe::app {

// The values the co-op, online, versus and battle documents send with their commands, as a route
// converts them (routing::as<>).

// A yes or no: true only for a true boolean, so a command sent without one says no.
struct FlagValue {
  using Output = bool;
  static std::optional<bool> convert(const ui::UiValue& value) {
    const bool* flag = std::get_if<bool>(&value);
    return flag != nullptr && *flag;
  }
};

// A text (an item's id, a versus action); any other value is invalid.
struct TextValue {
  using Output = std::string;
  static std::optional<std::string> convert(const ui::UiValue& value) {
    const auto* text = std::get_if<std::string>(&value);
    return text != nullptr ? std::optional{*text} : std::nullopt;
  }
};

// A number (a command, a bag slot); any other value is invalid.
struct NumberValue {
  using Output = double;
  static std::optional<double> convert(const ui::UiValue& value) {
    const auto* number = std::get_if<double>(&value);
    return number != nullptr ? std::optional{*number} : std::nullopt;
  }
};

} // namespace dwe::app
