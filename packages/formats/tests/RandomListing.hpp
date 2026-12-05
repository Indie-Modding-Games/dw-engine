#pragma once

// A random listing for the Lua emitter's parity tests: every kind of instruction, IFs of every test
// with jump entries anywhere, and jumps, calls and choices to anywhere, so that its flow takes
// every shape the structuring pass handles and some it does not.

#include <ScriptYaml.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "StoryWorld.hpp"
#include "YamlListing.hpp"

namespace yaml_listing {

class RandomListing {
public:
  using Fields = std::vector<std::pair<std::string, std::string>>;

  // A listing of `count` instructions, 8 bytes apart.
  RandomListing(story_lua::Random& random, std::uint32_t count) : random_(&random), count_(count) {}

  YamlListing build() {
    YamlListing builder;
    builder.section(0xFE, 0);
    if (count_ > 6) {
      builder.section(0x51, anywhere());
    }
    for (std::uint32_t index = 0; index + 1 < count_; ++index) {
      add(builder, at(index));
    }
    builder.op(at(count_ - 1), "end_script");
    return builder;
  }

private:
  static std::uint32_t at(std::uint32_t index) { return index * 8; }
  std::uint32_t anywhere() { return at(random_->next(count_)); }
  std::string small() { return std::to_string(random_->next(4)); }

  std::string compare() {
    constexpr std::array<std::string_view, 6> Names = {"eq", "ne", "ge", "le", "gt", "lt"};
    return std::string{Names.at(random_->next(6))};
  }

  Fields combine(Fields fields) {
    const auto pick = random_->next(4);
    if (pick == 1) {
      fields.emplace_back("combine", "and");
    } else if (pick == 2) {
      fields.emplace_back("combine", "or");
    }
    return fields;
  }

  void add(YamlListing& builder, std::uint32_t here) {
    switch (random_->next(14)) {
    case 0:
      builder.jump(here, "jump_to", anywhere());
      break;
    case 1:
    case 2:
      builder.branch(here, entries());
      break;
    case 3:
      builder.op(here, random_->next(3) == 0 ? "end_section" : "delay", {{"frames", small()}});
      break;
    case 4:
      addChoice(builder, here);
      break;
    case 5:
      builder.jump(here, "jump_and_link", anywhere());
      break;
    case 6:
      builder.op(here, "jump_return");
      break;
    case 7:
      addLeaf(builder, here);
      break;
    case 8:
      builder.op(here, "show_textbox");
      break;
    case 9:
      builder.op(
          here, "entity_walk_to",
          {{"entity", random_->next(2) == 0 ? "tamer" : "partner"}, {"x", "-5"}, {"z", small()}});
      break;
    default:
      builder.op(here, "play_sound", {{"bank", small()}, {"sound", small()}});
      break;
    }
  }

  // An IF of one to three tests, each maybe followed by a jump entry, and a last jump entry.
  std::vector<Entry> entries() {
    std::vector<Entry> list;
    const std::uint32_t tests = 1 + random_->next(3);
    for (std::uint32_t index = 0; index < tests; ++index) {
      list.push_back(test());
      if (random_->next(3) == 0) {
        list.push_back({.test = random_->next(2) == 0 ? "goto_if_true" : "goto_if_false",
                        .fields = {{"target", dwe::formats::script::labelName(anywhere())}}});
      }
    }
    list.push_back({.test = random_->next(2) == 0 ? "goto_if_true" : "goto_if_false",
                    .fields = {{"target", dwe::formats::script::labelName(anywhere())}}});
    return list;
  }

  Entry test() {
    switch (random_->next(8)) {
    case 0: {
      Entry entry{.test = "trigger", .fields = combine({{"trigger", small()}})};
      if (random_->next(2) == 0) {
        entry.fields.emplace_back("clear", "true");
      }
      return entry;
    }
    case 1:
      return {.test = "pstat",
              .fields = combine({{"compare", compare()}, {"pstat", small()}, {"value", small()}})};
    case 2: {
      constexpr std::array<std::string_view, 4> Values = {"0", "1", "65535", "65534"};
      return {.test = "stat",
              .fields = combine({{"stat", random_->next(2) == 0 ? "9" : "3"},
                                 {"compare", compare()},
                                 {"value", std::string{Values.at(random_->next(4))}}})};
    }
    case 3:
      return {.test = "money",
              .fields = combine(
                  {{"compare", compare()}, {"value", random_->next(2) == 0 ? "-1" : small()}})};
    case 4:
      return {.test = "card",
              .fields = combine({{"card", small()}, {"compare", compare()}, {"value", small()}})};
    case 5:
      return {.test = "item_count",
              .fields = combine({{"item", small()}, {"compare", compare()}, {"value", small()}})};
    case 6:
      return {.test = "move", .fields = combine({{"move", small()}, {"negate", small()}})};
    default:
      return {.test = "condition", .fields = combine({{"mask", small()}, {"negate", small()}})};
    }
  }

  void addChoice(YamlListing& builder, std::uint32_t here) {
    std::vector<std::uint32_t> targets;
    const std::uint32_t arms = 1 + random_->next(3);
    targets.reserve(arms);
    for (std::uint32_t arm = 0; arm < arms; ++arm) {
      targets.push_back(anywhere());
    }
    builder.choice(here, random_->next(2) == 0 ? "switch" : "set_selection",
                   static_cast<std::uint8_t>(random_->next(4)), targets);
  }

  void addLeaf(YamlListing& builder, std::uint32_t here) {
    constexpr std::array<std::string_view, 6> Leaves = {
        "jump_to_file", "warp_to", "teleport", "jump_to_file_and_link", "set_script", "end_script"};
    builder.op(here, std::string{Leaves.at(random_->next(6))},
               {{"script", small()}, {"section", small()}});
  }

  story_lua::Random* random_;
  std::uint32_t count_;
};

} // namespace yaml_listing
