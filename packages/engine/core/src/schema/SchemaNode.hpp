#pragma once

#include <CoreYaml.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "pattern/SchemaPattern.hpp"
#include "schema/SchemaTypes.hpp"

namespace dwe::core {

// The rules of a schema for each kind of value. Schemas are named by their index in CompiledSchema.
struct ObjectRules {
  std::vector<std::pair<std::string, std::size_t>> properties;
  // A pattern, the schema of the keys it matches.
  std::vector<std::pair<std::size_t, std::size_t>> patternProperties;
  std::vector<std::string> required;
  bool additionalAllowed = true;
  std::optional<std::size_t> additional;
  std::optional<std::size_t> propertyNames;
  std::optional<std::size_t> minProperties;
  std::optional<std::size_t> maxProperties;
};

struct ArrayRules {
  std::optional<std::size_t> items;
  std::optional<std::size_t> minItems;
  std::optional<std::size_t> maxItems;
  bool uniqueItems = false;
};

struct NumberRules {
  std::optional<double> minimum;
  std::optional<double> maximum;
  std::optional<double> exclusiveMinimum;
  std::optional<double> exclusiveMaximum;
};

struct StringRules {
  std::optional<std::size_t> minLength;
  std::optional<std::size_t> maxLength;
  std::optional<std::size_t> pattern;
};

// What a value must equal, whatever its kind.
struct ValueRules {
  std::optional<std::vector<YamlNode>> allowed;
  std::optional<YamlNode> constant;
};

// The schemas the value itself must match: its $ref, at least one of anyOf, exactly one of oneOf,
// or not the one of not.
struct Applicators {
  std::optional<std::size_t> ref;
  std::vector<std::size_t> anyOf;
  std::vector<std::size_t> oneOf;
  std::optional<std::size_t> negated;
};

struct SchemaNode {
  TypeMask types = 0; // 0 takes any type
  ObjectRules object;
  ArrayRules array;
  NumberRules number;
  StringRules string;
  ValueRules value;
  Applicators applied;
  std::vector<std::pair<std::string, std::string>> annotations;
};

struct CompiledSchema {
  std::vector<SchemaNode> nodes; // the root is node 0
  std::vector<SchemaPattern> patterns;
};

} // namespace dwe::core
