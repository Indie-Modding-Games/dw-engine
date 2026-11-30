#pragma once

#include <dwe/assets/text_table.hpp>

#include <string_view>
#include <vector>

#include "language_choice.hpp"

namespace dwe::app::first_run {

// A table of texts of one language from the team's game pack; empty (logged) when missing.
[[nodiscard]] assets::TextTable readTextTable(std::string_view language, std::string_view name);

// The game pack's languages that have a LanguageTable, the reference one always among them.
[[nodiscard]] std::vector<LanguageChoice> languageChoices();

} // namespace dwe::app::first_run
