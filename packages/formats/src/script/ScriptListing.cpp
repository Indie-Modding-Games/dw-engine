#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>

#include <yaml/yaml_values.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "../messages.hpp"
#include "listing_vocabulary.hpp"
#include "script/ListingOperands.hpp"

namespace dwe::formats::script {

namespace {

using core::YamlNode;
using listing_read::parseLabel;
using listing_read::readArguments;
using listing_read::readConditions;
using listing_read::readLabels;
using listing_read::readNumber;

// The keys of a listing (script_yaml.cpp: scriptToYaml).
constexpr std::string_view SectionsKey = "sections";
constexpr std::string_view InstructionsKey = "instructions";
constexpr std::string_view IdKey = "id";
constexpr std::string_view AtKey = "at";
constexpr std::string_view OpKey = "op";
constexpr std::string_view TargetKey = "target";
constexpr std::string_view ConditionsKey = "conditions";
constexpr std::string_view CasesKey = "cases";
constexpr std::string_view OptionsKey = "options";
constexpr std::string_view CancelMarkerKey = "cancel_marker";
constexpr std::string_view ScriptKey = "script";
constexpr std::string_view SectionKey = "section";

// The jump entries of an IF.
std::vector<ConditionalJump> jumpsOf(std::span<const Condition> conditions) {
  std::vector<ConditionalJump> jumps;
  for (std::size_t entry = 0; entry < conditions.size(); ++entry) {
    const Condition& condition = conditions[entry];
    const auto target = argumentNamed(condition.arguments, TargetKey);
    if ((condition.test == ConditionTest::GotoIfTrue ||
         condition.test == ConditionTest::GotoIfFalse) &&
        target) {
      jumps.push_back({.entry = entry,
                       .whenTrue = condition.test == ConditionTest::GotoIfTrue,
                       .target = static_cast<std::uint32_t>(*target)});
    }
  }
  return jumps;
}

// Fills in what the instruction does to the flow from its operands, its IF entries and, for a
// SWITCH or a SET_SELECTION, its cases or options.
ListingInstruction withFlow(ListingInstruction instruction, std::vector<std::uint32_t> choices) {
  const auto argument = [&](std::string_view name) {
    return argumentNamed(instruction.arguments, name);
  };
  switch (instruction.role) {
  case FlowRole::Jump:
  case FlowRole::Call:
    if (const auto target = argument(TargetKey)) {
      instruction.targets = {static_cast<std::uint32_t>(*target)};
    }
    break;
  case FlowRole::Switch:
  case FlowRole::Selection:
    instruction.targets = std::move(choices);
    break;
  case FlowRole::FileCall:
  case FlowRole::FileJump:
    if (const auto script = argument(ScriptKey), section = argument(SectionKey);
        script && section) {
      instruction.reference = ScriptReference{.script = static_cast<std::uint16_t>(*script),
                                              .section = static_cast<std::uint16_t>(*section)};
    }
    break;
  default:
    break;
  }
  instruction.conditionalJumps = jumpsOf(instruction.conditions);
  return instruction;
}

core::Result<std::vector<std::uint32_t>> readChoices(const YamlNode& node, FlowRole role) {
  if (role == FlowRole::Switch) {
    return readLabels(node.find(CasesKey));
  }
  if (role == FlowRole::Selection) {
    return readLabels(node.find(OptionsKey));
  }
  return std::vector<std::uint32_t>{};
}

// The text of an instruction that carries one; nothing for the others.
core::Result<std::optional<std::string>>
readText(const YamlNode& node, std::optional<std::uint8_t> opcode, std::size_t index) {
  if (!opcode || !vocabulary::carriesText(*opcode)) {
    return std::nullopt;
  }
  const YamlNode* text = node.find(vocabulary::TextKey);
  if (text == nullptr) {
    return core::fail(
        messages::formatMessage(messages::ListingMissingKey, index, vocabulary::TextKey));
  }
  if (!text->isScalar()) {
    return core::fail(
        messages::formatMessage(messages::ListingNotString, index, vocabulary::TextKey));
  }
  return std::optional<std::string>{text->text()};
}

core::Result<ListingInstruction> readInstruction(const YamlNode& node, std::size_t index) {
  const auto offset = readNumber(node, AtKey, index);
  if (!offset) {
    return std::unexpected{offset.error()};
  }
  const YamlNode* op = node.find(OpKey);
  if (op == nullptr || !op->isScalar()) {
    return core::fail(messages::formatMessage(messages::ListingMissingKey, index, OpKey));
  }
  const auto opcode = opcodeNamed(op->text());
  const FlowRole role = opcode ? opcodeFlowRole(*opcode) : FlowRole::Plain;
  auto arguments = opcode ? readArguments(node, opcodeOperands(*opcode), false, index)
                          : core::Result<std::vector<Argument>>{};
  auto conditions = arguments ? readConditions(node.find(ConditionsKey), index)
                              : core::Result<std::vector<Condition>>{};
  auto choices = conditions ? readChoices(node, role) : core::Result<std::vector<std::uint32_t>>{};
  auto text = choices ? readText(node, opcode, index) : core::Result<std::optional<std::string>>{};
  if (!arguments) {
    return std::unexpected{arguments.error()};
  }
  if (!conditions) {
    return std::unexpected{conditions.error()};
  }
  if (!choices) {
    return std::unexpected{choices.error()};
  }
  if (!text) {
    return std::unexpected{text.error()};
  }
  const YamlNode* marker = node.find(CancelMarkerKey);
  return withFlow(
      {.offset = *offset,
       .op = op->text(),
       .role = role,
       .targets = {},
       .conditionalJumps = {},
       .reference = std::nullopt,
       .arguments = std::move(*arguments),
       .conditions = std::move(*conditions),
       .text = std::move(*text),
       .cancelMarker = marker != nullptr && marker->isScalar() && marker->text() == "true"},
      std::move(*choices));
}

core::Result<std::vector<ListingSection>> readSections(const YamlNode& sections) {
  std::vector<ListingSection> result;
  for (std::size_t index = 0; index < sections.items().size(); ++index) {
    const YamlNode& node = sections.items()[index];
    const auto id = readNumber(node, IdKey, index);
    const YamlNode* at = node.find(AtKey);
    const auto entry = at != nullptr ? parseLabel(*at) : parseLabel(YamlNode::scalar(""));
    if (!id || !entry) {
      return std::unexpected{!id ? id.error() : entry.error()};
    }
    result.push_back({.id = static_cast<std::uint16_t>(*id), .entry = *entry});
  }
  return result;
}

// Every section and target must be the start of an instruction.
core::Result<void> checkDestinations(const ScriptListing& listing) {
  for (const ListingSection& section : listing.sections) {
    if (!listing.indexAt(section.entry)) {
      return core::fail(
          messages::formatMessage(messages::ListingNoInstruction, "section", section.entry));
    }
  }
  for (const ListingInstruction& instruction : listing.instructions) {
    std::vector<std::uint32_t> destinations = instruction.targets;
    for (const ConditionalJump& jump : instruction.conditionalJumps) {
      destinations.push_back(jump.target);
    }
    for (const std::uint32_t destination : destinations) {
      if (!listing.indexAt(destination)) {
        return core::fail(
            messages::formatMessage(messages::ListingNoInstruction, "target", destination));
      }
    }
  }
  return {};
}

} // namespace

std::vector<ListingSection> ScriptListing::runnableSections() const {
  std::vector<ListingSection> runnable;
  for (const ListingSection& section : sections) {
    if (!std::ranges::contains(runnable, section.id, &ListingSection::id)) {
      runnable.push_back(section);
    }
  }
  return runnable;
}

std::optional<std::size_t> ScriptListing::indexAt(std::uint32_t offset) const {
  const auto found =
      std::ranges::lower_bound(instructions, offset, {}, &ListingInstruction::offset);
  if (found == instructions.end() || found->offset != offset) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(found - instructions.begin());
}

std::optional<std::int32_t> ListingInstruction::argument(std::string_view name) const {
  return argumentNamed(arguments, name);
}

FlowRole flowRoleOf(std::string_view op) {
  const auto opcode = opcodeNamed(op);
  return opcode ? opcodeFlowRole(*opcode) : FlowRole::Plain;
}

core::Result<ScriptListing> readScriptListing(const core::YamlNode& listing) {
  const YamlNode* sections = listing.isMapping() ? listing.find(SectionsKey) : nullptr;
  const YamlNode* instructions = listing.isMapping() ? listing.find(InstructionsKey) : nullptr;
  if (sections == nullptr || instructions == nullptr || !sections->isSequence() ||
      !instructions->isSequence()) {
    return core::fail(std::string{messages::ListingNotMapping});
  }
  ScriptListing result;
  auto readSectionList = readSections(*sections);
  if (!readSectionList) {
    return std::unexpected{readSectionList.error()};
  }
  result.sections = std::move(*readSectionList);
  for (std::size_t index = 0; index < instructions->items().size(); ++index) {
    auto instruction = readInstruction(instructions->items()[index], index);
    if (!instruction) {
      return std::unexpected{instruction.error()};
    }
    if (!result.instructions.empty() && instruction->offset <= result.instructions.back().offset) {
      return core::fail(messages::formatMessage(messages::ListingOutOfOrder, instruction->offset));
    }
    result.instructions.push_back(std::move(*instruction));
  }
  if (auto checked = checkDestinations(result); !checked) {
    return std::unexpected{checked.error()};
  }
  return result;
}

ScriptListing listingOf(const Disassembly& disassembly) {
  ScriptListing listing;
  for (const ScriptSection& section : disassembly.header.sections) {
    listing.sections.push_back({.id = section.id, .entry = section.offset});
  }
  for (const Instruction& instruction : disassembly.instructions) {
    std::vector<std::uint32_t> choices(instruction.targets.begin(), instruction.targets.end());
    listing.instructions.push_back(withFlow({.offset = instruction.offset,
                                             .op = std::string{opcodeName(instruction.opcode)},
                                             .role = opcodeFlowRole(instruction.opcode),
                                             .targets = {},
                                             .conditionalJumps = {},
                                             .reference = std::nullopt,
                                             .arguments = instruction.arguments,
                                             .conditions = instruction.conditions,
                                             .text = instruction.text,
                                             .cancelMarker = instruction.selectionEndMarker},
                                            std::move(choices)));
  }
  return listing;
}

} // namespace dwe::formats::script
