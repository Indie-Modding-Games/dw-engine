#include <CoreLog.hpp>
#include <UiContractCrossing.hpp>
#include <UiContractLookup.hpp>
#include <UiContractScreens.hpp>
#include <UiContractValue.hpp>

#include <format>
#include <optional>

namespace dwe::ui {

void ContractCrossing::warnUnnamed(std::string_view owner, std::string_view name) {
  if (unnamed_.emplace(std::format("{}.{}", owner, name)).second) {
    core::logWarning("ui: the contract gives {} no {}, so the backend does not see it", owner,
                     name);
  }
}

std::vector<dwe_ui_field> ContractCrossing::argumentFields(const ContractKeys& keys,
                                                           std::uint32_t screen,
                                                           const UiArguments& arguments) {
  std::vector<dwe_ui_field> fields;
  fields.reserve(arguments.size());
  for (const auto& [name, value] : arguments) {
    if (const std::optional<dwe_ui_key> key = argumentKey(keys.table(), screen, name)) {
      fields.push_back(
          {.key = *key, .value = this->value(kindOf(keys.table(), key->entry), cValueOf(value))});
    } else {
      warnUnnamed(ContractScreens{keys.table()}.name(screen), name);
    }
  }
  return fields;
}

std::vector<dwe_ui_field> ContractCrossing::eventFields(const ContractKeys& keys,
                                                        std::uint16_t event,
                                                        const UiArguments& table) {
  std::vector<dwe_ui_field> fields;
  const dwe_ui_result* result = resultOf(keys.table(), event);
  if (result == nullptr) {
    return fields;
  }
  fields.reserve(table.size());
  for (const auto& [name, value] : table) {
    if (const std::optional<std::uint16_t> field = resultFieldOf(*keys.table(), *result, name)) {
      const ContractKind kind = kindOf(*keys.table(), keys.table()->result_fields[*field - 1]);
      fields.push_back({.key = {.entry = *field, .index = {0, 0, 0}},
                        .value = this->value(kind, cValueOf(value))});
    } else {
      warnUnnamed(keys.name({.entry = event, .index = {0, 0, 0}}), name);
    }
  }
  return fields;
}

} // namespace dwe::ui
