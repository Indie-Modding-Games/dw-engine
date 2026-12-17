#include "EfeInstructionYaml.hpp"

#include <yaml/yaml_values.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace dwe::formats::effect {

namespace {

using core::YamlNode;
using yaml::null;
using yaml::number;
using yaml::quoted;

constexpr std::uint8_t InstructionFillByte = 0xCD;

std::string variableText(const EfeVariable& variable) {
  const std::string_view space = variable.space == EfeSpace::Base ? "base" : "instance";
  return variable.offset < 0 ? std::format("{}-{:#06x}", space, -variable.offset)
                             : std::format("{}+{:#06x}", space, variable.offset);
}

void setVariable(YamlNode& node, std::string_view key, const EfeVariable& variable) {
  node.set(std::string{key}, quoted(variableText(variable)));
  if (variable.flag != 0 && variable.flag != EfeBaseFlag) {
    node.set(std::format("{}_flag", key), quoted(std::format("{:#06x}", variable.flag)));
  }
}

void setVariableAndWidth(YamlNode& node, const EfeInstruction& in) {
  setVariable(node, "variable", in.variable);
  node.set("width", number(static_cast<int>(in.width)));
}

// BTL_pushEFEVariableAddress does not read the variant: the tool wrote the width of what the
// address points at there (4, 2, 1), or left it fill.
void setAddress(YamlNode& node, const EfeInstruction& in) {
  setVariable(node, "address", in.variable);
  if (in.variant() == 1 || in.variant() == 2 || in.variant() == 4) {
    node.set("declared_width", number(in.variant()));
  } else if (in.variant() != InstructionFillByte) {
    node.set("variant", quoted(std::format("{:#04x}", in.variant())));
  }
}

void setIndexed(YamlNode& node, const EfeInstruction& in) {
  node.set("table", quoted(std::format("base+{:#06x}", in.target)));
  node.set("width", number(static_cast<int>(in.width)));
  setVariable(node, "index", in.variable);
  node.set("index_width", number(static_cast<int>(in.indexWidth)));
}

void setSpawn(YamlNode& node, const EfeInstruction& in) {
  node.set("count", number(in.count));
  node.set("table", quoted(std::format("base+{:#06x}", in.target)));
  node.set("stride", number(in.stride));
  node.set("ordinal", number(in.ordinal));
}

void setIgnored(YamlNode& node, const EfeInstruction& in) {
  for (const EfeIgnoredOperand& ignored : efeIgnoredOperands(in.opcode)) {
    if (!in.isUsualIgnored(ignored)) {
      node.set(std::string{ignored.name},
               quoted(std::format("{:#06x}", in.ignoredValue(ignored.index))));
    }
  }
}

} // namespace

std::string efeOffsetText(std::int64_t offset) {
  return offset < 0 ? std::format("-{:#06x}", -offset) : std::format("{:#06x}", offset);
}

bool EfeInstructionYaml::isLabel(std::uint32_t offset) const {
  return std::cmp_equal(offset, header_->startScript) ||
         std::cmp_equal(offset, header_->initScript) ||
         std::ranges::binary_search(analysis_->labels, offset);
}

std::string EfeInstructionYaml::labelName(std::int32_t offset) const {
  if (offset == header_->startScript) {
    return "start";
  }
  if (offset == header_->initScript) {
    return "init";
  }
  return std::format("l_{:04x}", offset);
}

// What a sub-op argument or a pop received: the immediate, the variable or the address that was
// pushed.
YamlNode EfeInstructionYaml::pushed(std::optional<std::size_t> push, EfeArgKind kind) const {
  if (!push) {
    return null();
  }
  const EfeInstruction& in = scripts_->instructions[*push];
  switch (in.opcode) {
  case EfeOpcode::PushImmediate:
    return number(in.value);
  case EfeOpcode::PushVariable:
    return quoted(variableText(in.variable));
  default:
    if (kind == EfeArgKind::Code && in.variable.space == EfeSpace::Base &&
        isLabel(static_cast<std::uint32_t>(in.variable.offset))) {
      return quoted(labelName(in.variable.offset));
    }
    return quoted("&" + variableText(in.variable));
  }
}

YamlNode EfeInstructionYaml::instruction(std::size_t index) const {
  const EfeInstruction& in = scripts_->instructions[index];
  YamlNode node = YamlNode::mapping();
  if (isLabel(in.offset)) {
    node.set("label", quoted(labelName(static_cast<std::int32_t>(in.offset))));
  }
  node.set("at", quoted(efeOffsetText(in.offset)));
  node.set("op", YamlNode::scalar(std::string{efeOpcodeName(in.opcode)}));
  setOperands(node, index);
  setIgnored(node, in);
  return node;
}

void EfeInstructionYaml::setOperands(YamlNode& node, std::size_t index) const {
  const EfeInstruction& in = scripts_->instructions[index];
  switch (in.opcode) {
  case EfeOpcode::LoadImmediate:
  case EfeOpcode::PushImmediate:
    node.set("value", number(in.value));
    break;
  case EfeOpcode::LoadVariable:
  case EfeOpcode::PushVariable:
    setVariableAndWidth(node, in);
    break;
  case EfeOpcode::PushAddress:
    setAddress(node, in);
    break;
  case EfeOpcode::PopToVariable:
    setVariable(node, "variable", in.variable);
    node.set("value", pushed(analysis_->arguments[index].front(), EfeArgKind::Value));
    break;
  case EfeOpcode::LoadIndexed:
    setIndexed(node, in);
    break;
  case EfeOpcode::ApplyOperator:
    setVariableAndWidth(node, in);
    node.set("operator", YamlNode::scalar(std::string{efeOperatorName(in.op)}));
    break;
  case EfeOpcode::BranchIf:
    setVariableAndWidth(node, in);
    node.set("comparison", YamlNode::scalar(std::string{efeComparisonName(in.comparison)}));
    node.set("target", quoted(labelName(in.target)));
    break;
  case EfeOpcode::Jump:
  case EfeOpcode::Call:
    node.set("target", quoted(labelName(in.target)));
    break;
  case EfeOpcode::SubOp:
    setSubOp(node, index);
    break;
  case EfeOpcode::Spawn:
    setSpawn(node, in);
    break;
  case EfeOpcode::LoadRandom:
  case EfeOpcode::Stop:
  case EfeOpcode::Stop6:
  case EfeOpcode::Stop8:
  case EfeOpcode::Return:
    break;
  }
}

void EfeInstructionYaml::setSubOp(YamlNode& node, std::size_t index) const {
  const EfeSubOpSpec& spec = efeSubOp(scripts_->instructions[index].subOp);
  node.set("sub", YamlNode::scalar(std::string{spec.name}));
  if (spec.args.empty()) {
    return;
  }
  YamlNode args = YamlNode::mapping();
  for (std::size_t k = 0; k < spec.args.size(); ++k) {
    args.set(std::string{spec.args[k].name},
             pushed(analysis_->arguments[index][k], spec.args[k].kind));
  }
  node.set("args", std::move(args));
}

} // namespace dwe::formats::effect
