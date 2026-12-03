#pragma once

#include <dwe/ui/ui.hpp>

#include <string>

namespace dwe::app {

// A UI value as a log shows it: true or false, the number, the text, or "-" for none.
[[nodiscard]] std::string uiValueText(const ui::UiValue& value);

} // namespace dwe::app
