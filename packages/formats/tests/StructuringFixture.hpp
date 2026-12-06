#pragma once

// Listings built as their YAML with only the operands that steer the flow, and the checks the
// structuring tests make on what the pass gives.

#include <CoreYaml.hpp>
#include <ScriptListing.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptYaml.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <utility>
#include <variant>

#include "script/ScriptControlFlow.hpp"
#include "structure_parity.hpp"

namespace structuring_fixture {

using dwe::core::YamlNode;
using dwe::formats::script::buildScriptFlow;
using dwe::formats::script::labelName;
using dwe::formats::script::readScriptListing;
using dwe::formats::script::ScriptListing;
using dwe::formats::script::StatementList;
using dwe::formats::script::StructuredScript;
using dwe::formats::script::structureScript;
using dwe::formats::script::StructuringOptions;

template <typename T>
inline std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

inline YamlNode text(std::string value) {
  return YamlNode::scalar(std::move(value));
}

inline YamlNode hexNumber(std::uint32_t value) {
  return text(std::format("0x{:04x}", value));
}

// Builds a listing the way scriptToYaml writes it, with only the operands that steer the flow.
class ListingBuilder {
public:
  ListingBuilder& section(std::uint16_t id, std::uint32_t at) {
    YamlNode node = YamlNode::mapping();
    node.set("id", hexNumber(id));
    node.set("at", text(labelName(at)));
    sections_.append(std::move(node));
    return *this;
  }

  ListingBuilder& op(std::uint32_t at, std::string name) {
    instructions_.append(instruction(at, std::move(name)));
    return *this;
  }

  ListingBuilder& jump(std::uint32_t at, std::string name, std::uint32_t target) {
    YamlNode node = instruction(at, std::move(name));
    node.set("target", text(labelName(target)));
    instructions_.append(std::move(node));
    return *this;
  }

  // An IF that tests a variable, then jumps on each jump entry: {jumps when true, target}.
  ListingBuilder& branch(std::uint32_t at,
                         const std::vector<std::pair<bool, std::uint32_t>>& gotos) {
    YamlNode conditions = YamlNode::sequence();
    YamlNode test = YamlNode::mapping();
    test.set("test", text("pstat"));
    test.set("compare", text("eq"));
    test.set("pstat", text("5"));
    test.set("value", text("1"));
    conditions.append(std::move(test));
    for (const auto& [whenTrue, target] : gotos) {
      YamlNode entry = YamlNode::mapping();
      entry.set("test", text(whenTrue ? "goto_if_true" : "goto_if_false"));
      entry.set("target", text(labelName(target)));
      conditions.append(std::move(entry));
    }
    YamlNode node = instruction(at, "if");
    node.set("conditions", std::move(conditions));
    instructions_.append(std::move(node));
    return *this;
  }

  ListingBuilder& choice(std::uint32_t at, std::string name,
                         const std::vector<std::uint32_t>& targets) {
    YamlNode labels = YamlNode::sequence();
    for (const std::uint32_t target : targets) {
      labels.append(text(labelName(target)));
    }
    const bool selection = name == "set_selection";
    YamlNode node = instruction(at, std::move(name));
    node.set(selection ? "options" : "cases", std::move(labels));
    if (selection) {
      node.set("text", text("A selection"));
    }
    instructions_.append(std::move(node));
    return *this;
  }

  ListingBuilder& fileJump(std::uint32_t at, std::string name, std::uint16_t script,
                           std::uint16_t section) {
    YamlNode node = instruction(at, std::move(name));
    node.set("script", text(std::to_string(script)));
    node.set("section", text(std::to_string(section)));
    instructions_.append(std::move(node));
    return *this;
  }

  [[nodiscard]] YamlNode yaml() const {
    YamlNode listing = YamlNode::mapping();
    listing.set("sections", sections_);
    listing.set("instructions", instructions_);
    return listing;
  }

  [[nodiscard]] ScriptListing listing() const {
    auto read = readScriptListing(yaml());
    REQUIRE_MESSAGE(read.has_value(), errorOf(read));
    return std::move(*read);
  }

private:
  // An instruction with every operand its op has set to 0, but the labels, which the caller sets.
  static YamlNode instruction(std::uint32_t at, std::string name) {
    YamlNode node = YamlNode::mapping();
    node.set("at", hexNumber(at));
    const auto opcode = dwe::formats::script::opcodeNamed(name);
    node.set("op", text(std::move(name)));
    for (const auto& field : opcode ? dwe::formats::script::opcodeOperands(*opcode)
                                    : std::vector<dwe::formats::script::OperandField>{}) {
      if (field.kind != dwe::formats::script::ArgumentKind::Label) {
        node.set(std::string{field.name}, text("0"));
      }
    }
    return node;
  }

  YamlNode sections_ = YamlNode::sequence();
  YamlNode instructions_ = YamlNode::sequence();
};

inline StructuredScript structure(const ScriptListing& listing,
                                  const StructuringOptions& options = {}) {
  auto script = structureScript(listing, options);
  REQUIRE_MESSAGE(script.has_value(), errorOf(script));
  return std::move(*script);
}

// Every routine runs the instructions its graph runs, and leaves a statement only by a structured
// transfer (no jump).
inline void checkParity(const ScriptListing& listing, const StructuredScript& script) {
  const auto flow = buildScriptFlow(listing);
  REQUIRE(flow.has_value());
  CHECK(structure_parity::TransferCheck::goesNowhereElse(script));
  for (const auto& routine : script.routines) {
    CAPTURE(routine.instruction);
    CAPTURE(structure_parity::Outline::of(routine.body));
    CHECK(structure_parity::runsLikeTheGraph(listing, flow->graph, script, routine,
                                             structure_parity::ParitySeeds));
  }
}

// The block an instruction starts, which the test requires to exist.
inline dwe::formats::script::BlockId blockAt(const dwe::formats::script::ControlFlowGraph& graph,
                                             std::size_t instruction) {
  const auto block = graph.blockAt(instruction);
  REQUIRE(block.has_value());
  return block.value_or(0);
}

template <typename T>
inline const T& statementAt(const StatementList& list, std::size_t index) {
  REQUIRE(index < list.size());
  REQUIRE(std::holds_alternative<T>(list[index].node));
  return std::get<T>(list[index].node);
}

// A routine that structures with no fallback, which the test requires.
inline StructuredScript structureWhole(const ScriptListing& listing) {
  StructuredScript script = structure(listing);
  INFO(structure_parity::Outline::of(script.routines[0].body));
  CHECK_FALSE(script.routines[0].fallback.has_value());
  return script;
}

// Two paths that reach the same three set_trigger outside the join: a shared tail if it is long
// enough.
inline ScriptListing sharedTailListing() {
  return ListingBuilder{}
      .section(0xFE, 0x00)
      .branch(0x00, {{true, 0x10}})
      .op(0x08, "play_sound")
      .branch(0x0a, {{true, 0x18}})
      .op(0x10, "set_trigger")
      .op(0x12, "set_trigger")
      .op(0x14, "set_trigger")
      .op(0x16, "end_section")
      .op(0x18, "end_script")
      .listing();
}

} // namespace structuring_fixture
