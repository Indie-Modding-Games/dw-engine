#include "reading/AnswerReader.hpp"

#include <ScriptLuaStack.hpp>

#include <algorithm>
#include <format>
#include <limits>
#include <string>
#include <utility>

namespace dwe::ui_answers {
namespace {

// How many places a list has, up to its last value; a key takes as many.
std::uint32_t placesOf(const sol::table& table, bool fromZero) {
  lua_Integer last = fromZero ? -1 : 0;
  for (const auto& [key, item] : table) {
    if (key.is<lua_Integer>()) {
      last = std::max(last, key.as<lua_Integer>());
    }
  }
  return static_cast<std::uint32_t>(
      std::min<lua_Integer>(last + (fromZero ? 1 : 0), std::numeric_limits<std::uint16_t>::max()));
}

bool has(const dwe_ui_result_field& field, unsigned flag) {
  return (field.flags & flag) != 0;
}

} // namespace

ui::UiValue valueOf(const sol::object& value) {
  const auto pushed = sol::stack::push_pop(value);
  return script::plainValueAt(value.lua_state(), -1);
}

core::Result<std::vector<ui::AnswerRow>> AnswerReader::read(const sol::table& answer,
                                                            const dwe_ui_result& result) {
  const Shape shape{.field = 0, .first = result.first_field, .count = result.field_count};
  if ((result.flags & DWE_UI_RESULT_LIST) != 0) {
    list(answer, shape, {});
  } else {
    addTable(0, {}, 1);
    record(answer, shape, {});
  }
  if (!mismatch_.empty()) {
    return std::unexpected{core::Error{std::exchange(mismatch_, {})}};
  }
  return std::exchange(rows_, {});
}

void AnswerReader::addTable(std::uint16_t field, const Place& place, std::uint32_t count) {
  rows_.push_back({.field = field, .at = place.at, .value = {}, .count = count});
}

void AnswerReader::record(const sol::table& table, const Shape& shape, const Place& place) {
  for (std::uint16_t at = 0; at < shape.count; ++at) {
    const auto index = static_cast<std::uint16_t>(shape.first + at);
    const sol::object value = table.raw_get<sol::object>(fields_[index].name);
    if (value.valid() && value.get_type() != sol::type::lua_nil) {
      field(value, index, place);
    }
  }
}

void AnswerReader::list(const sol::table& table, const Shape& shape, const Place& place) {
  const std::uint32_t places = placesOf(table, shape.fromZero);
  addTable(shape.field, place, places);
  Place inner = place;
  inner.depth = place.depth + 1;
  for (std::uint32_t at = 0; at < places; ++at) {
    const sol::object item = table.raw_get<sol::object>(at + (shape.fromZero ? 0U : 1U));
    inner.at[place.depth] = static_cast<std::uint16_t>(at);
    if (shape.count == 0) {
      rows_.push_back({.field = shape.field, .at = inner.at, .value = valueOf(item)});
    } else if (item.is<sol::table>()) {
      record(item.as<sol::table>(), shape, inner);
    }
  }
}

void AnswerReader::field(const sol::object& value, std::uint16_t index, const Place& place) {
  const dwe_ui_result_field& declared = fields_[index];
  const auto number = static_cast<std::uint16_t>(index + 1);
  const Shape shape{.field = number,
                    .first = declared.first_field,
                    .count = declared.field_count,
                    .fromZero = has(declared, DWE_UI_RESULT_FROM_ZERO)};
  const bool table = has(declared, DWE_UI_RESULT_LIST) || declared.field_count > 0;
  if (table != value.is<sol::table>()) {
    mismatch_ = std::format("{} is {}, not {}", declared.name, table ? "a value" : "a table",
                            table ? "a table" : "a value");
  } else if (!table) {
    rows_.push_back({.field = number, .at = place.at, .value = valueOf(value)});
  } else if (has(declared, DWE_UI_RESULT_LIST)) {
    list(value.as<sol::table>(), shape, place);
  } else {
    addTable(number, place, 1);
    record(value.as<sol::table>(), shape, place);
  }
}

} // namespace dwe::ui_answers
