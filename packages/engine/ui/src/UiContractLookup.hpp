#pragma once

#include <dwe_ui_backend.h>

#include <cstdint>
#include <optional>
#include <string_view>

namespace dwe::ui {

// What a contract entry or a field of a result holds: DWE_UI_V_*, and the id set of an enum.
struct ContractKind {
  std::uint8_t value = DWE_UI_V_ANY;
  const dwe_ui_id_set* set = nullptr;
};

// Lookups in the contract's table by name; they find nothing without a table.

// An argument of that screen; other screens may have one of the same name.
[[nodiscard]] std::optional<dwe_ui_key> argumentKey(const dwe_ui_contract* contract,
                                                    std::uint32_t screen, std::string_view name);
// What an event, a query or an action gives as a table.
[[nodiscard]] const dwe_ui_result* resultOf(const dwe_ui_contract* contract, std::uint16_t entry);
// The key.entry of a row that holds that field of a result: its place in result_fields, from 1.
[[nodiscard]] std::optional<std::uint16_t>
resultFieldOf(const dwe_ui_contract& contract, const dwe_ui_result& result, std::string_view name);
[[nodiscard]] ContractKind kindOf(const dwe_ui_contract* contract, std::uint16_t entry);
[[nodiscard]] ContractKind kindOf(const dwe_ui_contract& contract,
                                  const dwe_ui_result_field& field);

} // namespace dwe::ui
