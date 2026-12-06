#pragma once

#include <JsonSchema.hpp>

#include <string_view>

namespace dwe::core {

bool isNumeric(ScalarType type);

// The value of an integer or number scalar. Integers past the range of a double lose precision,
// which no limit of a schema needs.
double numberValue(const YamlNode& scalar, ScalarType type);

bool isTrueText(std::string_view text);

// The name of a node's type as JSON Schema calls it: object, array or the scalar's.
std::string_view nodeTypeName(const YamlNode& node);

// Compares two values as JSON does: numbers by value, other scalars by type and text, sequences
// item by item and mappings key by key in any order.
bool sameValue(const YamlNode& lhs, const YamlNode& rhs);

} // namespace dwe::core
