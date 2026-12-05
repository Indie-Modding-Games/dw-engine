#pragma once

// A script listing built as its YAML, the way dwx writes it and a mod edits it, for the Lua emitter
// and reader tests.

#include <CoreYaml.hpp>
#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>
#include <ScriptYaml.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <format>
#include <string>
#include <utility>
#include <vector>

namespace yaml_listing {

using dwe::core::YamlNode;
using dwe::formats::script::ScriptListing;

inline YamlNode text(std::string value) {
  return YamlNode::scalar(std::move(value));
}

inline YamlNode label(std::uint32_t offset) {
  return text(dwe::formats::script::labelName(offset));
}

// An IF entry: a test with its operands, or a jump entry.
struct Entry {
  std::string test;
  std::vector<std::pair<std::string, std::string>> fields;
};

// Builds a listing as its YAML, the way dwx writes it and a mod edits it.
class YamlListing {
public:
  YamlListing& section(std::uint16_t id, std::uint32_t at) {
    YamlNode node = YamlNode::mapping();
    node.set("id", text(std::format("{:#06x}", id)));
    node.set("at", label(at));
    sections_.append(std::move(node));
    return *this;
  }

  // An instruction with the given operands; the ones not given are 0.
  YamlListing& op(std::uint32_t at, const std::string& name,
                  std::vector<std::pair<std::string, std::string>> fields = {}) {
    instructions_.append(instruction(at, name, std::move(fields)));
    return *this;
  }

  YamlListing& jump(std::uint32_t at, const std::string& name, std::uint32_t target) {
    YamlNode node = instruction(at, name, {});
    node.set("target", label(target));
    instructions_.append(std::move(node));
    return *this;
  }

  YamlListing& branch(std::uint32_t at, const std::vector<Entry>& entries) {
    YamlNode conditions = YamlNode::sequence();
    for (const Entry& entry : entries) {
      YamlNode node = YamlNode::mapping();
      node.set("test", text(entry.test));
      for (const auto& [key, value] : entry.fields) {
        node.set(key, text(value));
      }
      conditions.append(std::move(node));
    }
    YamlNode node = instruction(at, "if", {});
    node.set("conditions", std::move(conditions));
    instructions_.append(std::move(node));
    return *this;
  }

  YamlListing& choice(std::uint32_t at, const std::string& name, std::uint8_t pstat,
                      const std::vector<std::uint32_t>& targets) {
    const bool selection = name == "set_selection";
    YamlNode node = instruction(at, name, {{"count", std::to_string(targets.size())}});
    YamlNode labels = YamlNode::sequence();
    for (const std::uint32_t target : targets) {
      labels.append(label(target));
    }
    node.set(selection ? "options" : "cases", std::move(labels));
    if (selection) {
      node.set("text", YamlNode::scalar("Yes\nNo", YamlNode::ScalarStyle::Quoted));
    } else {
      node.set("pstat", text(std::to_string(pstat)));
    }
    instructions_.append(std::move(node));
    return *this;
  }

  [[nodiscard]] dwe::core::Result<ScriptListing> read() const {
    YamlNode listing = YamlNode::mapping();
    listing.set("sections", sections_);
    listing.set("instructions", instructions_);
    return dwe::formats::script::readScriptListing(listing);
  }

  [[nodiscard]] ScriptListing listing() const {
    auto read = this->read();
    REQUIRE_MESSAGE(read.has_value(), (read ? std::string{} : read.error().message));
    return std::move(*read);
  }

private:
  // Every operand of the op is 0 but the given ones (an operand the op does not have is left out)
  // and the labels, which the caller sets.
  static YamlNode instruction(std::uint32_t at, const std::string& name,
                              std::vector<std::pair<std::string, std::string>> fields) {
    YamlNode node = YamlNode::mapping();
    node.set("at", text(std::format("{:#06x}", at)));
    const auto opcode = dwe::formats::script::opcodeNamed(name);
    const auto operands = opcode ? dwe::formats::script::opcodeOperands(*opcode)
                                 : std::vector<dwe::formats::script::OperandField>{};
    node.set("op", text(name));
    for (const auto& field : operands) {
      if (field.kind == dwe::formats::script::ArgumentKind::Label) {
        continue;
      }
      std::string value = "0";
      for (auto& [key, given] : fields) {
        if (key == field.name) {
          value = given;
        }
      }
      node.set(std::string{field.name}, text(std::move(value)));
    }
    if (name == "show_textbox") {
      node.set("text", YamlNode::scalar("Hello", YamlNode::ScalarStyle::Quoted));
    }
    return node;
  }

  YamlNode sections_ = YamlNode::sequence();
  YamlNode instructions_ = YamlNode::sequence();
};

} // namespace yaml_listing
