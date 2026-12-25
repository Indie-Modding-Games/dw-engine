#pragma once

#include <string_view>

namespace dwe::ui {

// The attribute element:set_prompt leaves on an element: the action it shows (Ui::promptActions
// reads it).
inline constexpr std::string_view PromptActionAttribute = "data-prompt-action";
inline constexpr std::string_view PromptSymbolAttribute = "data-prompt-symbol";

} // namespace dwe::ui
