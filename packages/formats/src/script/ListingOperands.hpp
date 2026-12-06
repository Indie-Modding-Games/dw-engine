#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <ScriptDisassembly.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

// The numbers, labels, operands and IF entries of a listing document, read the way scriptToYaml
// (ScriptYaml.cpp) writes them.
namespace dwe::formats::script::listing_read {

// A label: l_ and the offset in hex.
core::Result<std::uint32_t> parseLabel(const core::YamlNode& node);

core::Result<std::uint32_t> readNumber(const core::YamlNode& mapping, std::string_view key,
                                       std::size_t index);

core::Result<std::vector<std::uint32_t>> readLabels(const core::YamlNode* list);

core::Result<std::vector<Argument>> readArguments(const core::YamlNode& node,
                                                  std::span<const OperandField> fields,
                                                  bool inCondition, std::size_t index);

core::Result<std::vector<Condition>> readConditions(const core::YamlNode* list, std::size_t index);

} // namespace dwe::formats::script::listing_read
