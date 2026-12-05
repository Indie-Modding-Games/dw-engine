#include "schema/SchemaScalars.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <system_error>

namespace dwe::core {

namespace {

bool isDecimalDigit(char c) {
  return c >= '0' && c <= '9';
}

bool isHexDigit(char c) {
  return isDecimalDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool isOctalDigit(char c) {
  return c >= '0' && c <= '7';
}

bool allOf(std::string_view text, bool (*predicate)(char)) {
  return !text.empty() && std::ranges::all_of(text, predicate);
}

std::string_view withoutSign(std::string_view text) {
  return text.starts_with('-') || text.starts_with('+') ? text.substr(1) : text;
}

bool isIntegerText(std::string_view text) {
  if (text.starts_with("0x")) {
    return allOf(text.substr(2), isHexDigit);
  }
  if (text.starts_with("0o")) {
    return allOf(text.substr(2), isOctalDigit);
  }
  return allOf(withoutSign(text), isDecimalDigit);
}

bool isInfinityText(std::string_view text) {
  const std::string_view body = withoutSign(text);
  return body == ".inf" || body == ".Inf" || body == ".INF";
}

bool isNanText(std::string_view text) {
  return text == ".nan" || text == ".NaN" || text == ".NAN";
}

// [-+]? ( . [0-9]+ | [0-9]+ ( . [0-9]* )? ) ( [eE] [-+]? [0-9]+ )?
bool isNumberText(std::string_view text) {
  if (isInfinityText(text) || isNanText(text)) {
    return true;
  }
  const std::string_view body = withoutSign(text);
  std::size_t position = 0;
  std::size_t digits = 0;
  const auto skipDigits = [&] {
    while (position < body.size() && isDecimalDigit(body[position])) {
      ++position;
      ++digits;
    }
  };
  skipDigits();
  if (position < body.size() && body[position] == '.') {
    ++position;
    skipDigits();
  }
  if (digits == 0) {
    return false;
  }
  if (position < body.size() && (body[position] == 'e' || body[position] == 'E')) {
    return allOf(withoutSign(body.substr(position + 1)), isDecimalDigit);
  }
  return position == body.size();
}

std::string_view scalarTypeName(ScalarType type) {
  switch (type) {
  case ScalarType::Null:
    return "null";
  case ScalarType::Boolean:
    return "boolean";
  case ScalarType::Integer:
    return "integer";
  case ScalarType::Number:
    return "number";
  case ScalarType::String:
    return "string";
  }
  return "string";
}

} // namespace

ScalarType scalarType(const YamlNode& scalar) {
  if (scalar.style() == YamlNode::ScalarStyle::Quoted) {
    return ScalarType::String;
  }
  const std::string& text = scalar.text();
  if (text.empty() || text == "~" || text == "null" || text == "Null" || text == "NULL") {
    return ScalarType::Null;
  }
  if (isTrueText(text) || text == "false" || text == "False" || text == "FALSE") {
    return ScalarType::Boolean;
  }
  if (isIntegerText(text)) {
    return ScalarType::Integer;
  }
  if (isNumberText(text)) {
    return ScalarType::Number;
  }
  return ScalarType::String;
}

bool isNumeric(ScalarType type) {
  return type == ScalarType::Integer || type == ScalarType::Number;
}

double numberValue(const YamlNode& scalar, ScalarType type) {
  const std::string& text = scalar.text();
  if (type == ScalarType::Integer && (text.starts_with("0x") || text.starts_with("0o"))) {
    std::uint64_t value = 0;
    const int base = text[1] == 'x' ? 16 : 8;
    const auto [end, error] =
        std::from_chars(text.data() + 2, text.data() + text.size(), value, base);
    return error == std::errc{} ? static_cast<double>(value)
                                : std::numeric_limits<double>::infinity();
  }
  if (isNanText(text)) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  if (isInfinityText(text)) {
    return text.starts_with('-') ? -std::numeric_limits<double>::infinity()
                                 : std::numeric_limits<double>::infinity();
  }
  // strtod reads every form the checks above let through, and saturates to infinity like a JSON
  // reader would.
  return std::strtod(text.c_str(), nullptr);
}

bool isTrueText(std::string_view text) {
  return text == "true" || text == "True" || text == "TRUE";
}

std::string_view nodeTypeName(const YamlNode& node) {
  if (node.isMapping()) {
    return "object";
  }
  if (node.isSequence()) {
    return "array";
  }
  return scalarTypeName(scalarType(node));
}

bool sameValue(const YamlNode& lhs, const YamlNode& rhs) {
  if (lhs.isSequence() && rhs.isSequence()) {
    return std::ranges::equal(lhs.items(), rhs.items(), sameValue);
  }
  if (lhs.isMapping() && rhs.isMapping()) {
    return lhs.entries().size() == rhs.entries().size() &&
           std::ranges::all_of(lhs.entries(), [&rhs](const YamlEntry& entry) {
             const YamlNode* other = rhs.find(entry.key);
             return other != nullptr && sameValue(entry.value, *other);
           });
  }
  if (!lhs.isScalar() || !rhs.isScalar()) {
    return false;
  }
  const ScalarType lhsType = scalarType(lhs);
  const ScalarType rhsType = scalarType(rhs);
  if (isNumeric(lhsType) && isNumeric(rhsType)) {
    const double lhsValue = numberValue(lhs, lhsType);
    const double rhsValue = numberValue(rhs, rhsType);
    return !(lhsValue < rhsValue) && !(rhsValue < lhsValue);
  }
  if (lhsType != rhsType) {
    return false;
  }
  switch (lhsType) {
  case ScalarType::Null:
    return true;
  case ScalarType::Boolean:
    return isTrueText(lhs.text()) == isTrueText(rhs.text());
  default:
    return lhs.text() == rhs.text();
  }
}

} // namespace dwe::core
