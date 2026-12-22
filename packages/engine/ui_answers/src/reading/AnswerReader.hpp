#pragma once

#include <CoreError.hpp>
#include <UiContractAnswers.hpp>

#include <sol/sol.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace dwe::ui_answers {

// What a script gave as a contract value: nothing for a table or a function.
[[nodiscard]] ui::UiValue valueOf(const sol::object& value);

// Turns the table a query gave into rows, by its result's fields in the contract. What the contract
// does not name is left out; a table where it says a value, or the other way round, is an error.
class AnswerReader {
public:
  explicit AnswerReader(const dwe_ui_contract& contract)
      : fields_{contract.result_fields, contract.result_field_count} {}

  [[nodiscard]] core::Result<std::vector<ui::AnswerRow>> read(const sol::table& answer,
                                                              const dwe_ui_result& result);

private:
  // Where a value is: its place in each list around it.
  struct Place {
    std::array<std::uint16_t, 3> at{};
    std::size_t depth = 0;
  };
  // A list or a record and the fields its record, or each of its items, has.
  struct Shape {
    std::uint16_t field = 0;
    std::uint16_t first = 0;
    std::uint16_t count = 0;
    bool fromZero = false;
  };

  void record(const sol::table& table, const Shape& shape, const Place& place);
  void list(const sol::table& table, const Shape& shape, const Place& place);
  void field(const sol::object& value, std::uint16_t index, const Place& place);
  void addTable(std::uint16_t field, const Place& place, std::uint32_t count);

  std::span<const dwe_ui_result_field> fields_;
  std::vector<ui::AnswerRow> rows_;
  std::string mismatch_;
};

} // namespace dwe::ui_answers
