#pragma once

#include <UiValue.hpp>

#include <dwe_ui_backend.h>

namespace dwe::ui {

// A UiValue as a C value of dwe_ui_backend.h that borrows its text, and back.
[[nodiscard]] dwe_ui_value cValueOf(const UiValue& value);
[[nodiscard]] UiValue uiValueOf(const dwe_ui_value& value);

} // namespace dwe::ui
