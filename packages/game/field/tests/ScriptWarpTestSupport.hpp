#pragma once

#include <FieldScriptWarps.hpp>
#include <NewGameStory.hpp>
#include <TestSupportScriptWarpFixtures.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using dwe::game::field::Comparison;
using dwe::game::field::decide;
using dwe::game::field::evaluate;
using dwe::game::field::GuardBranch;
using dwe::game::field::GuardChoice;
using dwe::game::field::GuardFacts;
using dwe::game::field::GuardForget;
using dwe::game::field::GuardRecursion;
using dwe::game::field::GuardTest;
using dwe::game::field::newGameTriggers;
using dwe::game::field::parseScriptWarps;
using dwe::game::field::ScriptWarp;
using dwe::game::field::SignedScriptStat;
using dwe::game::field::TestCombine;
using dwe::game::field::TriggerState;
using dwe::game::field::Truth;
using dwe::game::field::UnknownPolicy;
using dwe::game::field::WarpGuard;
using dwe::game::field::warpOnCell;
using dwe::game::field::WarpVia;

template <typename T>
inline std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

// Trigger 5 is set, 6 is clear, every other one unknown.
inline const TriggerState knownTriggers = [](std::int32_t trigger) -> std::optional<bool> {
  if (trigger == 5) {
    return true;
  }
  if (trigger == 6) {
    return false;
  }
  return std::nullopt;
};

inline GuardTest trigger(std::int32_t number, bool clear,
                         TestCombine combine = TestCombine::Replace) {
  return {.test = "trigger", .combine = combine, .trigger = number, .clear = clear};
}

inline WarpGuard ifTests(std::vector<GuardTest> tests, bool holds) {
  return {.terms = {GuardBranch{.tests = std::move(tests), .holds = holds}}, .unstructured = false};
}

inline ScriptWarp guardedWarp(WarpGuard guard) {
  return {.map = "a",
          .via = WarpVia::Step,
          .section = 51,
          .targetMap = "b",
          .targetExit = 0,
          .scriptGuard = {},
          .guard = std::move(guard),
          .setsFlags = {},
          .source = "test"};
}

inline bool mentions(const std::vector<std::string>& allowed, std::string_view text) {
  return std::ranges::any_of(allowed,
                             [text](const std::string& reason) { return reason.contains(text); });
}
