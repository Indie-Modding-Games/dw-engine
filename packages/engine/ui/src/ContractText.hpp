#pragma once

#include <UiContractEntry.hpp>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// The screens in the order the contract first names them.
[[nodiscard]] std::vector<std::string_view>
contractScreens(std::span<const UiContractEntry> contract);

// The current UI API version as text.
[[nodiscard]] std::string contractVersionText();

// The name of a kind of entry in the contract's documents ("setting", "command"...).
[[nodiscard]] std::string_view contractKindName(UiContractKind kind);

// A text as a JSON string, quoted.
[[nodiscard]] std::string jsonString(std::string_view text);

} // namespace dwe::ui
