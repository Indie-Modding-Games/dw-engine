#include <UiValue.hpp>

#include <format>
#include <string>
#include <string_view>
#include <variant>

namespace dwe::ui {

std::string valueText(const UiValue& value, std::string_view none) {
  if (const auto* flag = std::get_if<bool>(&value)) {
    return *flag ? "true" : "false";
  }
  if (const auto* number = std::get_if<double>(&value)) {
    return std::format("{}", *number);
  }
  if (const auto* text = std::get_if<std::string>(&value)) {
    return *text;
  }
  return std::string{none};
}

} // namespace dwe::ui
