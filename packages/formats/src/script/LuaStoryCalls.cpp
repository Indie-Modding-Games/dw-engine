#include "LuaStoryCalls.hpp"

#include <dwe/formats/script/story_api_names.hpp>

#include <algorithm>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <string>

#include "listing_vocabulary.hpp"

namespace dwe::formats::script::lua {

namespace {

// A species' id the reader has no number for (a pack's own species); the walks never read it.
constexpr std::int64_t UnnumberedSpecies = -1;

// The op of each story function: storyFunctionName backwards.
const std::map<std::string, std::string, std::less<>>& opsByStoryName() {
  static const std::map<std::string, std::string, std::less<>> ops = [] {
    std::map<std::string, std::string, std::less<>> byName;
    for (unsigned opcode = 0; opcode <= std::numeric_limits<std::uint8_t>::max(); ++opcode) {
      const std::string_view op = opcodeName(static_cast<std::uint8_t>(opcode));
      if (!op.empty()) {
        byName.emplace(std::string{storyFunctionName(op)}, std::string{op});
      }
    }
    return byName;
  }();
  return ops;
}

} // namespace

std::optional<ListingInstruction> StoryCalls::instruction(const LuaExpression& call) {
  const auto found = opsByStoryName().find(call.text);
  const auto opcode = found != opsByStoryName().end() ? opcodeNamed(found->second) : std::nullopt;
  if (!opcode) {
    errors_->fail(call.line, std::format("story.{} is not a function of the story API", call.text));
    return std::nullopt;
  }
  ListingInstruction instruction = instructionOf(found->second, opcodeFlowRole(*opcode));
  if (vocabulary::carriesText(*opcode)) {
    if (call.operands.empty() || call.operands.front().kind != LuaExpression::Kind::String) {
      errors_->fail(call.line, std::format("story.{} takes its text key first", call.text));
      return std::nullopt;
    }
    instruction.text = call.operands.front().text;
    return instruction;
  }
  std::vector<OperandField> fields = opcodeOperands(*opcode);
  std::erase_if(fields,
                [](const OperandField& field) { return field.kind == ArgumentKind::Label; });
  if (fields.size() != call.operands.size()) {
    errors_->fail(call.line, std::format("story.{} takes {} operands, not {}", call.text,
                                         fields.size(), call.operands.size()));
    return std::nullopt;
  }
  for (std::size_t index = 0; index < fields.size(); ++index) {
    const auto value = operandValue(call, index, fields[index].kind);
    if (!value) {
      return std::nullopt;
    }
    instruction.arguments.push_back({.name = fields[index].name,
                                     .kind = fields[index].kind,
                                     .value = static_cast<std::int32_t>(*value)});
  }
  addReference(instruction);
  return instruction;
}

// An operand of an op: a number, PLAYER or PARTNER, or a species' id.
std::optional<std::int64_t> StoryCalls::operandValue(const LuaExpression& call, std::size_t index,
                                                     ArgumentKind kind) {
  const LuaExpression& operand = call.operands[index];
  if (operand.kind == LuaExpression::Kind::Number) {
    return operand.number;
  }
  if (kind == ArgumentKind::Species && operand.kind == LuaExpression::Kind::String) {
    return speciesNumber(operand.text);
  }
  if (isName(operand, "PLAYER")) {
    return vocabulary::PlayerEntity;
  }
  if (isName(operand, "PARTNER")) {
    return vocabulary::PartnerEntity;
  }
  errors_->fail(call.line, std::format("operand {} of story.{} is not a number, PLAYER or PARTNER",
                                       index + 1, call.text));
  return std::nullopt;
}

std::int64_t StoryCalls::speciesNumber(std::string_view id) const {
  const auto found = std::ranges::find(species_, id);
  return found == species_.end() ? UnnumberedSpecies : std::distance(species_.begin(), found);
}

} // namespace dwe::formats::script::lua
