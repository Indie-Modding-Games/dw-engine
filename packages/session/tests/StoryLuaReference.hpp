#pragma once

#include <ScriptListing.hpp>
#include <ScriptStoryApiNames.hpp>
#include <SessionStoryLua.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "story_lua_fixture.hpp"
#include "story_lua_harness.hpp"

// The reference interpreter the disc tests compare the story's Lua against.
namespace story_reference {

namespace script = dwe::formats::script;
namespace api = dwe::session::story_api;
using script::FlowRole;
using script::ListingInstruction;
using script::ScriptListing;
using story_lua::World;
using story_play::SectionRef;

constexpr std::size_t ReferenceSteps = 100'000;

inline std::string textSourceOf(std::uint16_t script) {
  return std::format("story_{:03}", script);
}

inline std::vector<std::int64_t> operandsOf(const ListingInstruction& instruction) {
  std::vector<std::int64_t> operands;
  for (const auto& argument : instruction.arguments) {
    if (argument.kind != script::ArgumentKind::Pad &&
        argument.kind != script::ArgumentKind::Label) {
      operands.push_back(argument.value);
    }
  }
  return operands;
}

inline std::int64_t inVariableRange(std::int64_t value) {
  return std::clamp<std::int64_t>(value, 0, story_play::OriginalRules.variableMax);
}

inline std::size_t indexOf(const ScriptListing& listing, std::uint32_t offset) {
  return listing.indexAt(offset).value_or(listing.instructions.size());
}

inline bool branches(FlowRole role) {
  return role == FlowRole::Jump || role == FlowRole::If || role == FlowRole::Switch ||
         role == FlowRole::Selection;
}

inline std::optional<std::size_t> entryOf(const std::map<std::uint16_t, ScriptListing>& listings,
                                          SectionRef section) {
  const auto listing = listings.find(section.script);
  if (listing == listings.end()) {
    return std::nullopt;
  }
  const auto found =
      std::ranges::find(listing->second.sections, section.section, &script::ListingSection::id);
  if (found == listing->second.sections.end()) {
    return std::nullopt;
  }
  return listing->second.indexAt(found->entry);
}

inline std::optional<std::size_t> branchOf(const ListingInstruction& instruction,
                                           const ScriptListing& listing, const World& world) {
  bool result = false;
  for (std::size_t index = 0; index < instruction.conditions.size(); ++index) {
    const auto& condition = instruction.conditions[index];
    if (condition.test == script::ConditionTest::GotoIfTrue ||
        condition.test == script::ConditionTest::GotoIfFalse) {
      if (result == (condition.test == script::ConditionTest::GotoIfTrue)) {
        const auto jump =
            std::ranges::find(instruction.conditionalJumps, index, &script::ConditionalJump::entry);
        return indexOf(listing, jump->target);
      }
      continue;
    }
    const bool holds = story_lua::evaluate(condition, world);
    switch (condition.combine) {
    case script::Combine::And:
      result = result && holds;
      break;
    case script::Combine::Or:
      result = result || holds;
      break;
    case script::Combine::Replace:
      result = holds;
      break;
    }
  }
  return std::nullopt;
}

// The jump a switch takes on its variable, if it has targets.
inline std::optional<std::size_t> switchTarget(const ScriptListing& listing,
                                               const ListingInstruction& instruction,
                                               const World& world) {
  if (instruction.targets.empty()) {
    return std::nullopt;
  }
  const std::size_t value =
      world.vars.at(story_lua::slot(instruction.argument("pstat").value_or(0)));
  return indexOf(listing, instruction.targets[std::min(value, instruction.targets.size() - 1)]);
}

struct ReferenceRun {
  story_lua::Outcome outcome;
  std::size_t deepestStack = 0;
  // The return frames held when a jump_to_file runs: the link depth the host must report.
  std::size_t deepestStackAtFileJump = 0;
  // jump_and_link calls made in MAPHEAD: their jump_return restores the map script as the base of
  // the relative jumps (script_interp.c: scriptInstruction10to27 saves ACTIVE_MAP_SCRIPT), while
  // Lua returns into MAPHEAD.
  std::size_t mapheadCalls = 0;
  // The branches MAPHEAD code took after such a return, which the original would take from the
  // map script's base.
  std::size_t mapheadBranchesAfterReturn = 0;
};

// The listings run as the original runs them, over a state the run changes: a stack of return
// frames that jump_to_file leaves alone.
class Reference {
public:
  Reference(const std::map<std::uint16_t, ScriptListing>& listings, World world, std::uint32_t seed,
            std::size_t eventLimit, std::span<const std::string> species)
      : listings_{&listings}, world_{std::move(world)}, eventLimit_{eventLimit}, species_{species} {
    random_.reset(seed);
  }

  ReferenceRun run(SectionRef start) {
    cursor_.script = start.script;
    const std::optional<std::size_t> entry = entryOf(*listings_, start);
    std::optional<std::string_view> status;
    if (entry) {
      cursor_.pc = *entry;
    } else {
      status = "error";
    }
    for (std::size_t step = 0; !status && step < ReferenceSteps; ++step) {
      status = advance();
    }
    run_.outcome.status = status.value_or("cut");
    return run_;
  }

private:
  struct Frame {
    std::uint16_t script = 0;
    std::size_t pc = 0;
  };

  struct Cursor {
    std::vector<Frame> stack;
    std::uint16_t script = 0;
    std::size_t pc = 0;
    bool baseIsMapScript = false;
  };

  // Runs one instruction; the status it ends the run with, if it does.
  std::optional<std::string_view> advance() {
    const ScriptListing& listing = listings_->at(cursor_.script);
    if (cursor_.pc >= listing.instructions.size()) {
      return "error";
    }
    const ListingInstruction& instruction = listing.instructions[cursor_.pc];
    if (branches(instruction.role) && cursor_.baseIsMapScript && cursor_.script == 0) {
      ++run_.mapheadBranchesAfterReturn;
    }
    switch (instruction.role) {
    case FlowRole::Plain:
    case FlowRole::LoadScript:
    case FlowRole::FileCall:
      return plain(instruction);
    case FlowRole::FileJump:
      return fileJump(instruction);
    case FlowRole::MapChange:
      return record(story_lua::callOf(instruction, textSourceOf(cursor_.script), species_))
                 ? "ended"
                 : "cut";
    case FlowRole::Call:
      call(indexOf(listing, instruction.targets.front()));
      return std::nullopt;
    case FlowRole::Return:
      return returnFromCall();
    case FlowRole::Jump:
      cursor_.pc = indexOf(listing, instruction.targets.front());
      return std::nullopt;
    case FlowRole::If:
      cursor_.pc = branchOf(instruction, listing, world_).value_or(cursor_.pc + 1);
      return std::nullopt;
    case FlowRole::Switch:
      return jumpTo(switchTarget(listing, instruction, world_));
    case FlowRole::Selection:
      return select(listing, instruction);
    case FlowRole::EndSection:
    case FlowRole::EndScript:
      return "ended";
    case FlowRole::Data:
      return "error";
    }
    return std::nullopt;
  }

  std::optional<std::string_view> plain(const ListingInstruction& instruction) {
    if (const auto status = apply(instruction, cursor_.script)) {
      return status;
    }
    ++cursor_.pc;
    return std::nullopt;
  }

  std::optional<std::string_view> fileJump(const ListingInstruction& instruction) {
    const SectionRef target{.script = instruction.reference->script,
                            .section = instruction.reference->section};
    if (!record(std::format("jump_to_file({},{})", target.script, target.section))) {
      return "cut";
    }
    run_.deepestStackAtFileJump = std::max(run_.deepestStackAtFileJump, cursor_.stack.size());
    const std::optional<std::string_view> status = jumpTo(entryOf(*listings_, target));
    if (!status) {
      cursor_.script = target.script;
      cursor_.baseIsMapScript = false;
    }
    return status;
  }

  // Goes to `target`, or ends the run with an error when there is none.
  std::optional<std::string_view> jumpTo(std::optional<std::size_t> target) {
    if (!target) {
      return "error";
    }
    cursor_.pc = *target;
    return std::nullopt;
  }

  void call(std::size_t target) {
    run_.mapheadCalls += cursor_.script == 0 ? 1 : 0;
    cursor_.stack.push_back({.script = cursor_.script, .pc = cursor_.pc + 1});
    run_.deepestStack = std::max(run_.deepestStack, cursor_.stack.size());
    cursor_.pc = target;
  }

  std::optional<std::string_view> returnFromCall() {
    if (cursor_.stack.empty()) {
      return "returned";
    }
    cursor_.baseIsMapScript = cursor_.stack.back().script == 0;
    cursor_.script = cursor_.stack.back().script;
    cursor_.pc = cursor_.stack.back().pc;
    cursor_.stack.pop_back();
    return std::nullopt;
  }

  std::optional<std::string_view> select(const ScriptListing& listing,
                                         const ListingInstruction& instruction) {
    if (!record(story_lua::callOf(instruction, textSourceOf(cursor_.script), species_))) {
      return "cut";
    }
    const std::size_t pick =
        world_.picks.at(picked_++ % world_.picks.size()) % (instruction.targets.size() + 1);
    cursor_.pc = pick < instruction.targets.size() ? indexOf(listing, instruction.targets[pick])
                                                   : cursor_.pc + 1;
    return std::nullopt;
  }

  bool record(std::string event) {
    if (run_.outcome.events.size() >= eventLimit_) {
      return false;
    }
    run_.outcome.events.push_back(std::move(event));
    return true;
  }

  bool writeVariable(std::int64_t variable, std::int64_t value) {
    const std::int64_t kept = inVariableRange(value);
    world_.vars.at(static_cast<std::size_t>(variable)) = static_cast<std::uint32_t>(kept);
    return record(std::format("var {} = {}", variable, kept));
  }

  // Runs a plain op; the status it ends the run with, if it does.
  std::optional<std::string_view> apply(const ListingInstruction& instruction,
                                        std::uint16_t current) {
    const std::string_view name = script::storyFunctionName(instruction.op);
    const std::vector<std::int64_t> operands = operandsOf(instruction);
    const auto variable = [&](std::size_t index) {
      return static_cast<std::int64_t>(world_.vars.at(static_cast<std::size_t>(operands[index])));
    };
    bool recorded = true;
    if (name == api::SetTrigger || name == api::UnsetTrigger) {
      if (std::cmp_greater_equal(operands[0], world_.triggers.size())) {
        return "error";
      }
      const bool set = name == api::SetTrigger;
      world_.triggers[static_cast<std::size_t>(operands[0])] = set;
      recorded = record(std::format("trigger {} = {}", operands[0], set ? 1 : 0));
    } else if (name == api::SetVariable) {
      recorded = writeVariable(operands[0], operands[1]);
    } else if (name == api::AddToVariable) {
      recorded = writeVariable(operands[0], variable(0) + operands[1]);
    } else if (name == api::ReduceVariable) {
      recorded = writeVariable(operands[0], variable(0) - operands[1]);
    } else if (name == api::CopyVariable) {
      recorded = writeVariable(operands[1], variable(0));
    } else if (name == api::StoreRandom) {
      const std::int64_t drawn = random_.next();
      recorded = writeVariable(operands[0], ((inVariableRange(operands[1]) + 1) * drawn) >> 15);
    } else if (name == api::Delay) {
      recorded = record(std::format("delay({})", std::max<std::int64_t>(operands[0], 1)));
    } else {
      recorded = record(story_lua::callOf(instruction, textSourceOf(current), species_));
    }
    return recorded ? std::nullopt : std::optional<std::string_view>{"cut"};
  }

  const std::map<std::uint16_t, ScriptListing>* listings_;
  World world_;
  std::size_t eventLimit_;
  std::span<const std::string> species_;
  story_play::SeededRandom random_;
  std::size_t picked_ = 0;
  ReferenceRun run_;
  Cursor cursor_;
};

} // namespace story_reference
