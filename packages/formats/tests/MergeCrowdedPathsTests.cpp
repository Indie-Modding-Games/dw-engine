#include <ScriptGuardedWalk.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "script/ScriptMapChanges.hpp"

namespace script = dwe::formats::script;

namespace {

constexpr std::uint16_t SharedTrigger = 7;
constexpr std::uint16_t FirstOwnTrigger = 100;

// A path to the instruction: the shared decision, then one of its own; it knows the shared trigger
// set and its own one.
script::GuardedInstruction pathTo(std::size_t instruction, std::uint16_t own) {
  const auto branch = [](std::uint16_t trigger) {
    return script::GuardTerm{script::BranchTerm{
        .place = {.script = 1, .instruction = trigger}, .tests = {}, .holds = true}};
  };
  return {.place = {.script = 1, .instruction = instruction},
          .guard = {.terms = {branch(SharedTrigger), branch(own)}, .unstructured = false},
          .effects = {{.trigger = SharedTrigger, .set = true}, {.trigger = own, .set = true}},
          .state = {{.trigger = SharedTrigger, .set = true}, {.trigger = own, .set = true}}};
}

} // namespace

TEST_CASE("more paths than the limit to one instruction go on as one, unstructured") {
  constexpr std::size_t Limit = 4;
  std::vector<script::GuardedInstruction> paths;
  for (std::uint16_t own = 0; own < Limit + 2; ++own) {
    paths.push_back(pathTo(50, FirstOwnTrigger + own));
  }
  for (std::uint16_t own = 0; own < Limit; ++own) {
    paths.push_back(pathTo(60, FirstOwnTrigger + own));
  }
  const auto merged = script::mergeCrowdedPaths(paths, Limit);
  REQUIRE(merged.size() == 1 + Limit);
  const script::GuardedInstruction& crowd = merged.front();
  CHECK(crowd.place.instruction == 50);
  CHECK(crowd.guard.unstructured);
  CHECK(crowd.guard.terms.size() == 1);
  CHECK(crowd.effects.size() == 1);
  REQUIRE(crowd.state.size() == 1);
  CHECK(crowd.state.front().trigger == SharedTrigger);
  for (std::size_t index = 1; index < merged.size(); ++index) {
    CHECK(merged[index] == paths[Limit + 2 + index - 1]);
  }
}
