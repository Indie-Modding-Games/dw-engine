#include "LuaStoryCalls.hpp"

#include <ScriptStoryApiNames.hpp>

#include <algorithm>
#include <format>
#include <functional>
#include <iterator>
#include <limits>
#include <string>
#include <string_view>

#include "listing_vocabulary.hpp"

namespace dwe::formats::script::lua {

namespace {

// A species' id the reader has no number for (a pack's own species); the walks never read it.
constexpr std::int64_t UnnumberedSpecies = -1;
// An item's id the reader has no number for (a pack's own item); the walks never read it.
constexpr std::int64_t UnnumberedItem = -1;
// The operand of the ops that change the map, which a map's id can name.
constexpr std::string_view ScreenOperand = "screen";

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

bool StoryCalls::isRecruitMark(const LuaExpression& call) {
  if (call.text != "set_recruited") {
    return false;
  }
  if (call.operands.empty() || call.operands.size() > 2 ||
      call.operands.front().kind != LuaExpression::Kind::String) {
    errors_->fail(call.line,
                  "story.set_recruited takes a species id and, optionally, whether it joined");
  }
  return true;
}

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
    const auto value = operandValue(call, index, fields[index]);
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

// An operand of an op: a number, PLAYER or PARTNER, a species' or an item's id or, given the maps,
// a map's.
std::optional<std::int64_t> StoryCalls::operandValue(const LuaExpression& call, std::size_t index,
                                                     const OperandField& field) {
  const LuaExpression& operand = call.operands[index];
  if (operand.kind == LuaExpression::Kind::Number) {
    return operand.number;
  }
  if ((field.kind == ArgumentKind::Species || field.kind == ArgumentKind::WideSpecies) &&
      operand.kind == LuaExpression::Kind::String) {
    return speciesNumber(operand.text);
  }
  if (field.name == vocabulary::ItemOperand && operand.kind == LuaExpression::Kind::String) {
    return itemNumber(operand.text);
  }
  if (field.name == ScreenOperand && operand.kind == LuaExpression::Kind::String &&
      !numbers_.maps.empty()) {
    return mapNumber(call, operand.text);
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
  const auto found = std::ranges::find(numbers_.species, id);
  return found == numbers_.species.end() ? UnnumberedSpecies
                                         : std::distance(numbers_.species.begin(), found);
}

std::int64_t StoryCalls::itemNumber(std::string_view id) const {
  const auto found = std::ranges::find(numbers_.items, id);
  return id.empty() || found == numbers_.items.end() ? UnnumberedItem
                                                     : std::distance(numbers_.items.begin(), found);
}

std::optional<std::int64_t> StoryCalls::mapNumber(const LuaExpression& call, std::string_view id) {
  const auto found = std::ranges::find(numbers_.maps, id);
  if (id.empty() || found == numbers_.maps.end()) {
    errors_->fail(call.line,
                  std::format("story.{} goes to map {}, which no pack has", call.text, id));
    return std::nullopt;
  }
  return std::distance(numbers_.maps.begin(), found);
}

} // namespace dwe::formats::script::lua
