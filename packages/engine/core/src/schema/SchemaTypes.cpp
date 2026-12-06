#include "schema/SchemaTypes.hpp"

namespace dwe::core {

TypeMask typeOf(const YamlNode& node) {
  if (node.isMapping()) {
    return ObjectType;
  }
  if (node.isSequence()) {
    return ArrayType;
  }
  switch (scalarType(node)) {
  case ScalarType::Null:
    return NullType;
  case ScalarType::Boolean:
    return BooleanType;
  case ScalarType::Integer:
    // Every integer is a number too.
    return IntegerType | NumberType;
  case ScalarType::Number:
    return NumberType;
  case ScalarType::String:
    return StringType;
  }
  return StringType;
}

std::string typeMaskText(TypeMask mask) {
  std::string text;
  for (const auto& [name, bit] : TypeNames) {
    if ((mask & bit) != 0) {
      text += text.empty() ? "" : " or ";
      text += name;
    }
  }
  return text;
}

} // namespace dwe::core
