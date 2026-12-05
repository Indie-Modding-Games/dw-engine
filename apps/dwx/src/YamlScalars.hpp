#pragma once

#include <CoreYaml.hpp>

#include <concepts>
#include <span>
#include <string>
#include <utility>

// The YAML scalars the extractors write: numbers, quoted text and pairs of numbers.
namespace dwe::dwx::yaml {

inline core::YamlNode number(std::integral auto value) {
  return core::YamlNode::scalar(std::to_string(value));
}

inline core::YamlNode quoted(std::string text) {
  return core::YamlNode::scalar(std::move(text), core::YamlNode::ScalarStyle::Quoted);
}

inline core::YamlNode numberPair(std::integral auto first, std::integral auto second) {
  core::YamlNode node = core::YamlNode::sequence();
  node.append(number(first));
  node.append(number(second));
  return node;
}

inline core::YamlNode quotedList(std::span<const std::string> texts) {
  core::YamlNode list = core::YamlNode::sequence();
  for (const auto& text : texts) {
    list.append(quoted(text));
  }
  return list;
}

} // namespace dwe::dwx::yaml
