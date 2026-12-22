#include <UiContract.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace dwe::contract {
namespace {

using ui::UiContractEntry;
using ui::UiContractKind;
using ui::UiResultField;
using ui::UiValueKind;

std::span<const dwe_ui_result> results() {
  return {dwe_ui_contract_table.results, dwe_ui_contract_table.result_count};
}

std::span<const dwe_ui_result_field> fieldsAt(std::uint16_t first, std::uint16_t count) {
  const std::span all{dwe_ui_contract_table.result_fields,
                      dwe_ui_contract_table.result_field_count};
  REQUIRE(std::size_t{first} + count <= all.size());
  return all.subspan(first, count);
}

UiValueKind valueOf(const dwe_ui_result_field& field) {
  switch (field.value_kind) {
  case DWE_UI_V_BOOL:
    return UiValueKind::Boolean;
  case DWE_UI_V_INT:
  case DWE_UI_V_F64:
    return UiValueKind::Number;
  case DWE_UI_V_ANY:
    return UiValueKind::Any;
  case DWE_UI_V_TABLE:
    return UiValueKind::Table;
  default:
    return UiValueKind::Text;
  }
}

bool has(std::uint8_t flags, int flag) {
  return (flags & flag) != 0;
}

void checkFields(std::span<const dwe_ui_result_field> made,
                 std::span<const UiResultField> declared) {
  REQUIRE(made.size() == declared.size());
  for (std::size_t at = 0; at < made.size(); ++at) {
    const dwe_ui_result_field& field = made[at];
    const UiResultField& wanted = declared[at];
    CAPTURE(wanted.name);
    CHECK(std::string_view{field.name} == wanted.name);
    CHECK(valueOf(field) == wanted.value);
    CHECK((field.value_kind == DWE_UI_V_INT) == wanted.whole);
    CHECK(has(field.flags, DWE_UI_RESULT_OPTIONAL) == wanted.optional);
    CHECK(has(field.flags, DWE_UI_RESULT_LIST) == wanted.list);
    CHECK(has(field.flags, DWE_UI_RESULT_FROM_ZERO) == wanted.fromZero);
    CHECK(field.room == wanted.room);
    CHECK((field.value_kind == DWE_UI_V_ENUM) == (field.id_set != 0));
    CHECK(field.id_set <= dwe_ui_contract_table.id_set_count);
    checkFields(fieldsAt(field.first_field, field.field_count), wanted.fields);
  }
}

} // namespace

TEST_CASE(
    "every query and action that gives a table, and every event, has its result in the C data") {
  CHECK(std::ranges::is_sorted(results(), {}, &dwe_ui_result::entry));
  std::size_t found = 0;
  for (const dwe_ui_entry_desc& entry :
       std::span{dwe_ui_contract_table.entries, dwe_ui_contract_table.entry_count}) {
    const bool gives = entry.kind == DWE_UI_K_EVENT ||
                       ((entry.kind == DWE_UI_K_QUERY || entry.kind == DWE_UI_K_ACTION) &&
                        entry.value_kind == DWE_UI_V_TABLE);
    const auto result = std::ranges::lower_bound(results(), entry.entry, {}, &dwe_ui_result::entry);
    const bool listed = result != results().end() && result->entry == entry.entry;
    CAPTURE(entry.name);
    CHECK(listed == gives);
    found += listed ? 1U : 0U;
  }
  CHECK(found == results().size());
}

TEST_CASE("the C results are the ones the contract's entries declare") {
  std::size_t checked = 0;
  for (const UiContractEntry& declared : gameUiContract()) {
    if (declared.result.fields.empty()) {
      continue;
    }
    CAPTURE(declared.name);
    const auto kind = declared.kind == UiContractKind::Query ? DWE_UI_K_QUERY : DWE_UI_K_ACTION;
    const std::span entries{dwe_ui_contract_table.entries, dwe_ui_contract_table.entry_count};
    const auto entry = std::ranges::find_if(entries, [&](const dwe_ui_entry_desc& found) {
      return found.kind == kind && declared.name == found.name;
    });
    REQUIRE(entry != entries.end());
    const auto result = std::ranges::find(results(), entry->entry, &dwe_ui_result::entry);
    REQUIRE(result != results().end());
    CHECK(has(result->flags, DWE_UI_RESULT_OPTIONAL) == declared.result.optional);
    CHECK(has(result->flags, DWE_UI_RESULT_LIST) == declared.result.list);
    CHECK(result->room == declared.result.room);
    checkFields(fieldsAt(result->first_field, result->field_count), declared.result.fields);
    ++checked;
  }
  const auto events = std::ranges::count_if(
      std::span{dwe_ui_contract_table.entries, dwe_ui_contract_table.entry_count},
      [](const dwe_ui_entry_desc& entry) { return entry.kind == DWE_UI_K_EVENT; });
  CHECK(checked + static_cast<std::size_t>(events) == results().size());
}

} // namespace dwe::contract
