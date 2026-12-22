#include <DweUiBackend.hpp>
#include <UiContractLookup.hpp>

#include <algorithm>
#include <iterator>
#include <span>

namespace dwe::ui {

std::optional<dwe_ui_key> argumentKey(const dwe_ui_contract* contract, std::uint32_t screen,
                                      std::string_view name) {
  if (contract == nullptr) {
    return std::nullopt;
  }
  const std::span entries{contract->entries, contract->entry_count};
  const auto found = std::ranges::find_if(entries, [&](const dwe_ui_entry_desc& entry) {
    return entry.kind == DWE_UI_K_ARGUMENT && entry.screen == screen && name == entry.name;
  });
  if (found == entries.end()) {
    return std::nullopt;
  }
  return dwe_ui_key{.entry = found->entry, .index = {0, 0, 0}};
}

const dwe_ui_result* resultOf(const dwe_ui_contract* contract, std::uint16_t entry) {
  if (contract == nullptr || contract->results == nullptr) {
    return nullptr;
  }
  const std::span results{contract->results, contract->result_count};
  const auto found = std::ranges::lower_bound(results, entry, {}, &dwe_ui_result::entry);
  return found != results.end() && found->entry == entry ? &*found : nullptr;
}

std::optional<std::uint16_t> resultFieldOf(const dwe_ui_contract& contract,
                                           const dwe_ui_result& result, std::string_view name) {
  const std::span fields = std::span{contract.result_fields, contract.result_field_count}.subspan(
      result.first_field, result.field_count);
  const auto found = std::ranges::find(
      fields, name, [](const dwe_ui_result_field& field) { return std::string_view{field.name}; });
  if (found == fields.end()) {
    return std::nullopt;
  }
  return static_cast<std::uint16_t>(result.first_field + std::distance(fields.begin(), found) + 1);
}

ContractKind kindOf(const dwe_ui_contract* contract, std::uint16_t entry) {
  if (contract == nullptr) {
    return {};
  }
  const std::span entries{contract->entries, contract->entry_count};
  const auto found = std::ranges::lower_bound(entries, entry, {}, &dwe_ui_entry_desc::entry);
  if (found == entries.end() || found->entry != entry) {
    return {};
  }
  return {.value = found->value_kind, .set = ui_backend::valueSetOf(*contract, entry)};
}

ContractKind kindOf(const dwe_ui_contract& contract, const dwe_ui_result_field& field) {
  return {.value = field.value_kind,
          .set = field.id_set == 0 ? nullptr : &contract.id_sets[field.id_set - 1]};
}

} // namespace dwe::ui
