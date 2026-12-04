#include "LuaListingBuilder.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <utility>
#include <variant>

#include "LuaLexer.hpp"
#include "LuaValues.hpp"

namespace dwe::formats::script::lua {

namespace {

bool sameInstruction(const ListingInstruction& lhs, const ListingInstruction& rhs) {
  return lhs.op == rhs.op && lhs.role == rhs.role && lhs.arguments == rhs.arguments &&
         lhs.targets == rhs.targets && lhs.reference == rhs.reference && lhs.text == rhs.text;
}

bool startsWith(const std::vector<Condition>& longer, const std::vector<Condition>& shorter) {
  return shorter.size() <= longer.size() &&
         std::equal(shorter.begin(), shorter.end(), longer.begin());
}

void renumber(StatementList& list, const std::vector<std::size_t>& indexOf);

// Each instruction a statement names, from its id to its index in the listing.
struct Renumbering {
  const std::vector<std::size_t>* indexOf;

  void operator()(RunStatement& node) const { node.first = (*indexOf)[node.first]; }
  void operator()(IfStatement& node) const {
    node.condition.instruction = (*indexOf)[node.condition.instruction];
    renumber(node.whenTrue, *indexOf);
    renumber(node.whenFalse, *indexOf);
  }
  void operator()(LoopStatement& node) const { renumber(node.body, *indexOf); }
  void operator()(ChoiceStatement& node) const {
    node.instruction = (*indexOf)[node.instruction];
    for (StatementList& arm : node.arms) {
      renumber(arm, *indexOf);
    }
  }
  void operator()(TailCallStatement& node) const {
    node.instruction = (*indexOf)[node.instruction];
  }
  void operator()(StateMachineStatement& node) const {
    for (MachineState& state : node.states) {
      renumber(state.body, *indexOf);
    }
  }
  void operator()(auto& /*node*/) const {}
};

void renumber(StatementList& list, const std::vector<std::size_t>& indexOf) {
  for (Statement& statement : list) {
    std::visit(Renumbering{&indexOf}, statement.node);
  }
}

} // namespace

std::size_t ListingBuilder::place(std::size_t line, ListingInstruction instruction,
                                  bool placeholder) {
  instruction.offset = offsetOf(line);
  if (lines_ != nullptr) {
    const auto found = byOffset_.find(instruction.offset);
    if (found != byOffset_.end()) {
      if (!placeholder) {
        merge(pending_[found->second], line, std::move(instruction));
      }
      return found->second;
    }
    byOffset_.emplace(instruction.offset, pending_.size());
  }
  pending_.push_back({.instruction = std::move(instruction), .placeholder = placeholder});
  return pending_.size() - 1;
}

// Another line at the offset of an instruction: the same instruction, or the IF with more of its
// entries.
void ListingBuilder::merge(Pending& existing, std::size_t line, ListingInstruction instruction) {
  if (existing.placeholder) {
    existing = {.instruction = std::move(instruction), .placeholder = false};
  } else if (!sameInstruction(existing.instruction, instruction)) {
    inconsistent(std::format("line {} runs another instruction than the other lines at "
                             "offset {:#06x}",
                             line, instruction.offset));
  } else if (startsWith(instruction.conditions, existing.instruction.conditions)) {
    existing.instruction.conditions = std::move(instruction.conditions);
  } else if (!startsWith(existing.instruction.conditions, instruction.conditions)) {
    inconsistent(std::format("the IF on line {} tests other entries than the other lines at "
                             "offset {:#06x}",
                             line, instruction.offset));
  }
}

std::size_t ListingBuilder::placeEntry(std::string_view function, std::size_t line) {
  const std::size_t entry = place(line, instructionOf({}, FlowRole::Plain), /*placeholder=*/true);
  if (!function.starts_with(RoutinePrefix) || lines_ == nullptr) {
    return entry;
  }
  const std::string_view digits = function.substr(RoutinePrefix.size());
  std::uint32_t named = 0;
  const auto [last, error] =
      std::from_chars(digits.data(), digits.data() + digits.size(), named, HexBase);
  if (error == std::errc{} && last == digits.data() + digits.size() &&
      named != pending_[entry].instruction.offset) {
    inconsistent(std::format("routines.{} starts at offset {:#06x} by the line map", function,
                             pending_[entry].instruction.offset));
  }
  return entry;
}

std::uint32_t ListingBuilder::offsetAt(std::size_t id) const {
  return pending_[id].instruction.offset;
}

void ListingBuilder::checkJump(std::size_t line, std::size_t id, std::string_view routine) {
  if (lines_ == nullptr) {
    return;
  }
  const auto found = lines_->find(line);
  if (found == lines_->end()) {
    return;
  }
  usedLines_.insert(line);
  if (found->second != pending_[id].instruction.offset) {
    inconsistent(std::format("line {} jumps to routines.{} at another offset", line, routine));
  }
}

void ListingBuilder::checkAllLinesUsed() {
  if (lines_ == nullptr || inconsistency_) {
    return;
  }
  for (const auto& [line, offset] : *lines_) {
    if (!usedLines_.contains(line)) {
      inconsistent(std::format("line {} has offset {:#06x} and runs no instruction", line, offset));
      return;
    }
  }
}

void ListingBuilder::finish(LuaListing& result) {
  std::vector<std::size_t> order(pending_.size());
  for (std::size_t index = 0; index < order.size(); ++index) {
    order[index] = index;
  }
  std::ranges::stable_sort(order, {},
                           [this](std::size_t id) { return pending_[id].instruction.offset; });
  std::vector<std::size_t> indexOf(pending_.size());
  for (std::size_t index = 0; index < order.size(); ++index) {
    indexOf[order[index]] = index;
    result.listing.instructions.push_back(std::move(pending_[order[index]].instruction));
  }
  for (StructuredRoutine& routine : result.structured.routines) {
    routine.instruction = indexOf[routine.instruction];
    renumber(routine.body, indexOf);
  }
}

std::uint32_t ListingBuilder::offsetOf(std::size_t line) {
  if (lines_ == nullptr) {
    return nextOffset_++;
  }
  const auto found = lines_->find(line);
  if (found == lines_->end()) {
    inconsistent(std::format("line {} runs an instruction and has no offset", line));
    return 0;
  }
  usedLines_.insert(line);
  return found->second;
}

void ListingBuilder::inconsistent(std::string message) {
  if (!inconsistency_) {
    inconsistency_ = std::move(message);
  }
}

} // namespace dwe::formats::script::lua
