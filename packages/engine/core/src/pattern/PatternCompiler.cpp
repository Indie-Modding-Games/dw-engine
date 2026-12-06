#include "pattern/PatternCompiler.hpp"

#include <algorithm>
#include <span>
#include <utility>

namespace dwe::core {

namespace {

constexpr std::size_t MaxProgramSize = 20000;

class ProgramBuilder {
public:
  bool emit(const PatternNode& node);
  std::size_t push(PatternOp op);
  std::vector<PatternInstruction> finish() { return std::move(program_); }

private:
  bool emitAlternation(std::span<const PatternNode> choices);
  bool emitRepeat(const PatternNode& child, std::size_t min, std::size_t max);

  std::vector<PatternInstruction> program_;
};

std::size_t ProgramBuilder::push(PatternOp op) {
  program_.emplace_back().op = op;
  return program_.size() - 1;
}

// Appends the code of a node; false when the program grows past its limit.
bool ProgramBuilder::emit(const PatternNode& node) {
  if (program_.size() > MaxProgramSize) {
    return false;
  }
  switch (node.kind) {
  case PatternNode::Kind::Set:
    program_[push(PatternOp::Byte)].set = node.set;
    return true;
  case PatternNode::Kind::Start:
    push(PatternOp::Start);
    return true;
  case PatternNode::Kind::End:
    push(PatternOp::End);
    return true;
  case PatternNode::Kind::Sequence:
    return std::ranges::all_of(node.children,
                               [this](const PatternNode& child) { return emit(child); });
  case PatternNode::Kind::Alternation:
    return emitAlternation(node.children);
  case PatternNode::Kind::Repeat:
    return emitRepeat(node.children.front(), node.min, node.max);
  }
  return false;
}

bool ProgramBuilder::emitAlternation(std::span<const PatternNode> choices) {
  std::vector<std::size_t> jumps;
  for (std::size_t i = 0; i + 1 < choices.size(); ++i) {
    const std::size_t split = push(PatternOp::Split);
    program_[split].x = split + 1;
    if (!emit(choices[i])) {
      return false;
    }
    jumps.push_back(push(PatternOp::Jump));
    program_[split].y = program_.size();
  }
  if (!emit(choices.back())) {
    return false;
  }
  for (const std::size_t jump : jumps) {
    program_[jump].x = program_.size();
  }
  return true;
}

bool ProgramBuilder::emitRepeat(const PatternNode& child, std::size_t min, std::size_t max) {
  for (std::size_t i = 0; i < min; ++i) {
    if (!emit(child)) {
      return false;
    }
  }
  if (max == Unbounded) {
    const std::size_t loop = push(PatternOp::Split);
    program_[loop].x = loop + 1;
    if (!emit(child)) {
      return false;
    }
    program_[push(PatternOp::Jump)].x = loop;
    program_[loop].y = program_.size();
    return true;
  }
  for (std::size_t i = min; i < max; ++i) {
    const std::size_t split = push(PatternOp::Split);
    program_[split].x = split + 1;
    if (!emit(child)) {
      return false;
    }
    program_[split].y = program_.size();
  }
  return true;
}

} // namespace

std::optional<std::vector<PatternInstruction>> compilePattern(const PatternNode& tree) {
  ProgramBuilder builder;
  if (!builder.emit(tree)) {
    return std::nullopt;
  }
  builder.push(PatternOp::Match);
  return builder.finish();
}

} // namespace dwe::core
