#include "effect/EffectYaml.hpp"

#include <format>

namespace dwe::assets::effect {

std::optional<std::int64_t> parseInteger(std::string_view text) {
  bool negative = false;
  if (text.starts_with('-')) {
    negative = true;
    text.remove_prefix(1);
  }
  std::optional<std::int64_t> value;
  if (text.starts_with("0x")) {
    value = parseNumber<std::int64_t>(text.substr(2), HexBase);
  } else {
    value = parseNumber<std::int64_t>(text, DecimalBase);
  }
  if (value && negative) {
    *value = -*value;
  }
  return value;
}

core::Result<std::string> textOf(const core::YamlNode& node, std::string_view key) {
  if (const core::YamlNode* value = node.find(key); value != nullptr && value->isScalar()) {
    return value->text();
  }
  return core::fail(std::format("line {}: no {}", node.line(), key));
}

core::Result<std::int64_t> integerOf(const core::YamlNode& node, std::string_view key) {
  auto text = textOf(node, key);
  if (!text) {
    return std::unexpected{text.error()};
  }
  const std::optional<std::int64_t> value = parseInteger(*text);
  if (!value) {
    return core::fail(std::format("line {}: {} is not a number: {}", node.line(), key, *text));
  }
  return *value;
}

} // namespace dwe::assets::effect
