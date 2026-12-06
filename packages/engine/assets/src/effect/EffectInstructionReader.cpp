#include "effect/EffectInstructionReader.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <optional>

#include "effect/EffectYaml.hpp"

namespace dwe::assets::effect {

namespace {

using core::YamlNode;

constexpr std::string_view LabelPrefix = "l_";
constexpr std::string_view BasePrefix = "base";
constexpr std::string_view InstancePrefix = "instance";

// The names script.yaml gives the opcodes, operators and comparisons, in their order.
constexpr auto OpcodeNames = std::to_array<std::string_view>(
    {"load_immediate", "load_variable", "load_random", "load_indexed", "apply_operator", "stop",
     "stop_6", "branch_if", "stop_8", "jump", "push_immediate", "push_variable", "push_address",
     "call", "sub", "return", "pop_to_variable", "spawn"});
constexpr auto OperatorNames = std::to_array<std::string_view>(
    {"set", "add", "subtract", "multiply", "divide", "modulo", "shift_left", "shift_right"});
constexpr auto ComparisonNames = std::to_array<std::string_view>(
    {"equal", "not_equal", "less", "less_or_equal", "greater", "greater_or_equal"});

template <typename T, std::size_t N>
std::optional<T> named(const std::array<std::string_view, N>& names, std::string_view name) {
  const auto found = std::ranges::find(names, name);
  if (found == names.end()) {
    return std::nullopt;
  }
  return static_cast<T>(found - names.begin());
}

core::Result<EffectVariable> variable(const YamlNode& node, std::string_view key) {
  auto text = textOf(node, key);
  if (!text) {
    return std::unexpected{text.error()};
  }
  std::string_view rest = *text;
  EffectVariable result;
  if (rest.starts_with(BasePrefix)) {
    result.base = true;
    rest.remove_prefix(BasePrefix.size());
  } else if (rest.starts_with(InstancePrefix)) {
    rest.remove_prefix(InstancePrefix.size());
  } else {
    return core::fail(std::format("line {}: {} is not a variable: {}", node.line(), key, *text));
  }
  const bool negative = rest.starts_with('-');
  if (rest.empty() || (rest.front() != '+' && !negative)) {
    return core::fail(std::format("line {}: {} is not a variable: {}", node.line(), key, *text));
  }
  const std::optional<std::int64_t> offset = parseInteger(rest.substr(1));
  if (!offset) {
    return core::fail(std::format("line {}: {} is not a variable: {}", node.line(), key, *text));
  }
  result.offset = static_cast<std::int16_t>(negative ? -*offset : *offset);
  return result;
}

core::Result<EffectWidth> widthOf(const YamlNode& node, std::string_view key) {
  auto width = integerOf(node, key);
  if (!width) {
    return std::unexpected{width.error()};
  }
  switch (*width) {
  case static_cast<std::int64_t>(EffectWidth::Int8):
    return EffectWidth::Int8;
  case static_cast<std::int64_t>(EffectWidth::Int16):
    return EffectWidth::Int16;
  case static_cast<std::int64_t>(EffectWidth::Int32):
    return EffectWidth::Int32;
  default:
    return core::fail(std::format("line {}: {} is not 1, 2 or 4", node.line(), key));
  }
}

core::Result<void> immediateOperand(const YamlNode& node, EffectInstruction& in) {
  auto value = integerOf(node, "value");
  if (!value) {
    return std::unexpected{value.error()};
  }
  in.value = static_cast<std::int16_t>(*value);
  return {};
}

core::Result<void> addressOperand(const YamlNode& node, EffectInstruction& in) {
  auto var = variable(node, in.opcode == EffectOpcode::PushAddress ? "address" : "variable");
  if (!var) {
    return std::unexpected{var.error()};
  }
  in.variable = *var;
  return {};
}

core::Result<void> subOperands(const YamlNode& node, EffectInstruction& in) {
  auto sub = textOf(node, "sub");
  if (!sub) {
    return std::unexpected{sub.error()};
  }
  in.sub = *sub;
  if (const YamlNode* args = node.find("args"); args != nullptr && args->isMapping()) {
    in.argCount = static_cast<std::uint8_t>(args->entries().size());
  }
  return {};
}

core::Result<void> operatorOperand(const YamlNode& node, EffectInstruction& in) {
  auto name = textOf(node, "operator");
  if (!name) {
    return std::unexpected{name.error()};
  }
  if (const auto op = named<EffectOperator>(OperatorNames, *name)) {
    in.op = *op;
    return {};
  }
  return core::fail(std::format("line {}: {} is not an operator", node.line(), *name));
}

} // namespace

core::Result<EffectInstruction> InstructionReader::instruction(const YamlNode& node) const {
  EffectInstruction in;
  auto at = integerOf(node, "at");
  auto name = textOf(node, "op");
  if (!at || !name) {
    return std::unexpected{!at ? at.error() : name.error()};
  }
  in.offset = static_cast<std::uint32_t>(*at);
  const std::optional<EffectOpcode> opcode = named<EffectOpcode>(OpcodeNames, *name);
  if (!opcode) {
    return core::fail(std::format("line {}: {} is not an op", node.line(), *name));
  }
  in.opcode = *opcode;
  auto filled = fill(node, in);
  if (!filled) {
    return std::unexpected{filled.error()};
  }
  return in;
}

core::Result<void> InstructionReader::fill(const YamlNode& node, EffectInstruction& in) const {
  switch (in.opcode) {
  case EffectOpcode::LoadImmediate:
  case EffectOpcode::PushImmediate:
    return immediateOperand(node, in);
  case EffectOpcode::LoadVariable:
  case EffectOpcode::PushVariable:
  case EffectOpcode::ApplyOperator:
  case EffectOpcode::BranchIf:
    return variableOperands(node, in);
  case EffectOpcode::PushAddress:
  case EffectOpcode::PopToVariable:
    return addressOperand(node, in);
  case EffectOpcode::LoadIndexed:
    return loadIndexedOperands(node, in);
  case EffectOpcode::Jump:
  case EffectOpcode::Call:
    return jumpOperands(node, in);
  case EffectOpcode::SubOp:
    return subOperands(node, in);
  case EffectOpcode::Spawn:
    return spawnOperands(node, in);
  case EffectOpcode::LoadRandom:
  case EffectOpcode::Stop:
  case EffectOpcode::Stop6:
  case EffectOpcode::Stop8:
  case EffectOpcode::Return:
    return {};
  }
  return {};
}

core::Result<void> InstructionReader::variableOperands(const YamlNode& node,
                                                       EffectInstruction& in) const {
  auto var = variable(node, "variable");
  auto width = widthOf(node, "width");
  if (!var || !width) {
    return std::unexpected{!var ? var.error() : width.error()};
  }
  in.variable = *var;
  in.width = *width;
  if (in.opcode == EffectOpcode::ApplyOperator) {
    return operatorOperand(node, in);
  }
  if (in.opcode == EffectOpcode::BranchIf) {
    return branchOperands(node, in);
  }
  return {};
}

core::Result<void> InstructionReader::branchOperands(const YamlNode& node,
                                                     EffectInstruction& in) const {
  auto name = textOf(node, "comparison");
  auto to = target(node, "target");
  if (!name || !to) {
    return std::unexpected{!name ? name.error() : to.error()};
  }
  in.target = *to;
  if (const auto comparison = named<EffectComparison>(ComparisonNames, *name)) {
    in.comparison = *comparison;
    return {};
  }
  return core::fail(std::format("line {}: {} is not a comparison", node.line(), *name));
}

core::Result<void> InstructionReader::loadIndexedOperands(const YamlNode& node,
                                                          EffectInstruction& in) const {
  auto table = target(node, "table");
  auto width = widthOf(node, "width");
  auto index = variable(node, "index");
  auto indexWidth = widthOf(node, "index_width");
  if (!table || !width || !index || !indexWidth) {
    return core::fail(std::format("line {}: load_indexed needs table, width, index and index_width",
                                  node.line()));
  }
  in.target = *table;
  in.width = *width;
  in.variable = *index;
  in.indexWidth = *indexWidth;
  return {};
}

core::Result<void> InstructionReader::jumpOperands(const YamlNode& node,
                                                   EffectInstruction& in) const {
  auto to = target(node, "target");
  if (!to) {
    return std::unexpected{to.error()};
  }
  in.target = *to;
  return {};
}

core::Result<void> InstructionReader::spawnOperands(const YamlNode& node,
                                                    EffectInstruction& in) const {
  auto count = integerOf(node, "count");
  auto table = target(node, "table");
  auto stride = integerOf(node, "stride");
  auto ordinal = integerOf(node, "ordinal");
  if (!count || !table || !stride || !ordinal) {
    return core::fail(
        std::format("line {}: spawn needs count, table, stride and ordinal", node.line()));
  }
  in.count = static_cast<std::int16_t>(*count);
  in.target = *table;
  in.stride = static_cast<std::int16_t>(*stride);
  in.ordinal = static_cast<std::uint8_t>(*ordinal);
  return {};
}

core::Result<std::int32_t> InstructionReader::target(const YamlNode& node,
                                                     std::string_view key) const {
  auto text = textOf(node, key);
  if (!text) {
    return std::unexpected{text.error()};
  }
  if (const auto found = labels_->find(*text); found != labels_->end()) {
    return static_cast<std::int32_t>(found->second);
  }
  if (text->starts_with(LabelPrefix)) {
    if (const auto value = parseNumber<std::int32_t>(
            std::string_view{*text}.substr(LabelPrefix.size()), HexBase)) {
      return *value;
    }
  }
  if (text->starts_with(BasePrefix)) {
    if (const auto value = parseInteger(std::string_view{*text}.substr(BasePrefix.size() + 1))) {
      return static_cast<std::int32_t>(*value);
    }
  }
  return core::fail(std::format("line {}: {} is not a label: {}", node.line(), key, *text));
}

} // namespace dwe::assets::effect
