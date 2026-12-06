#include "pattern/PikeMachine.hpp"

#include <limits>
#include <utility>
#include <vector>

namespace dwe::core {

namespace {

constexpr std::size_t Unmarked = std::numeric_limits<std::size_t>::max();

class PikeSearch {
public:
  PikeSearch(std::span<const PatternInstruction> program, std::string_view text)
      : program_(program), text_(text), marks_(program.size(), Unmarked) {}

  bool run() {
    std::vector<std::size_t> current;
    std::vector<std::size_t> next;
    for (std::size_t position = 0;; ++position) {
      if (addThreads(current, 0, position)) {
        return true;
      }
      if (position == text_.size()) {
        return false;
      }
      if (advance(current, next, position)) {
        return true;
      }
      std::swap(current, next);
    }
  }

private:
  // Moves every thread that takes the byte at position into next; true when one of them matches.
  bool advance(const std::vector<std::size_t>& current, std::vector<std::size_t>& next,
               std::size_t position) {
    const auto byte = static_cast<unsigned char>(text_[position]);
    next.clear();
    for (const std::size_t pc : current) {
      if (program_[pc].set.test(byte) && addThreads(next, pc + 1, position + 1)) {
        return true;
      }
    }
    return false;
  }

  // Adds the threads that start at pc, following jumps; true when one of them matches.
  bool addThreads(std::vector<std::size_t>& threads, std::size_t pc, std::size_t position) {
    pending_.assign(1, pc);
    while (!pending_.empty()) {
      const std::size_t at = pending_.back();
      pending_.pop_back();
      if (marks_[at] == position) {
        continue;
      }
      marks_[at] = position;
      if (visit(at, position, threads)) {
        return true;
      }
    }
    return false;
  }

  bool visit(std::size_t at, std::size_t position, std::vector<std::size_t>& threads) {
    const PatternInstruction& instruction = program_[at];
    switch (instruction.op) {
    case PatternOp::Byte:
      threads.push_back(at);
      break;
    case PatternOp::Match:
      return true;
    case PatternOp::Jump:
      pending_.push_back(instruction.x);
      break;
    case PatternOp::Split:
      pending_.push_back(instruction.y);
      pending_.push_back(instruction.x);
      break;
    case PatternOp::Start:
      if (position == 0) {
        pending_.push_back(at + 1);
      }
      break;
    case PatternOp::End:
      if (position == text_.size()) {
        pending_.push_back(at + 1);
      }
      break;
    }
    return false;
  }

  std::span<const PatternInstruction> program_;
  std::string_view text_;
  std::vector<std::size_t> marks_;
  std::vector<std::size_t> pending_;
};

} // namespace

bool pikeSearch(std::span<const PatternInstruction> program, std::string_view text) {
  return PikeSearch{program, text}.run();
}

} // namespace dwe::core
