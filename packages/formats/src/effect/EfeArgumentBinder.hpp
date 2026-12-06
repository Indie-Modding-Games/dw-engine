#pragma once

#include <EfeAnalysis.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

namespace dwe::formats::effect {

// The labels of the scripts and the push each sub-op argument pops, found by following the stack
// between labels. A code argument found on one pass is a label on the next, and a label cuts what a
// pass knows of the stack.
class EfeArgumentBinder {
public:
  EfeArgumentBinder(const EfeScripts& scripts, EfeAnalysis& analysis)
      : scripts_(&scripts), analysis_(&analysis) {}

  // Finds the labels and fills analysis.arguments.
  void run();

  [[nodiscard]] const std::set<std::uint32_t>& labels() const { return labels_; }

  // The base offset a push_address with the base flag pushed, or nothing.
  [[nodiscard]] std::optional<std::int32_t> baseAddress(std::optional<std::size_t> push) const;
  // The immediate a push_immediate pushed, or nothing.
  [[nodiscard]] std::optional<std::int32_t> immediate(std::optional<std::size_t> push) const;
  // How many values an index pushed from a variable can take, when the block that pushes it last
  // wrote it with a modulo by an immediate (`load_immediate n` then `apply_operator variable
  // modulo`): n, the indices 0 to n - 1. The dividend is taken as not negative; on the disc it is
  // the instance's frame counter.
  [[nodiscard]] std::optional<std::int32_t> moduloRange(std::optional<std::size_t> push) const;

private:
  void addLabel(std::int32_t target, std::uint32_t from);
  void collectBranchTargets();
  void bindArguments();
  void bindInstruction(std::size_t i);
  void bindSubOp(std::size_t i);
  std::optional<std::size_t> pop();

  const EfeScripts* scripts_;
  EfeAnalysis* analysis_;
  std::set<std::uint32_t> labels_;
  std::vector<std::optional<std::size_t>> stack_;
};

} // namespace dwe::formats::effect
