#pragma once

#include <CoreError.hpp>

#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <string>

#include "validate.hpp"

// What the tests that check the game's own packs with the extractor's code read and print.
namespace dwe::content::testing {

inline std::string readText(const std::filesystem::path& file) {
  std::ifstream stream{file, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, {}};
}

template <typename T>
std::string errorOf(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

// The problems of a report as dwx validate prints them, one per line.
inline std::string textOf(const dwx::ValidationReport& report) {
  std::string text;
  for (const dwx::ValidationProblem& problem : report.problems) {
    text +=
        std::format("{}:{}:{}: {}\n", problem.file, problem.line, problem.column, problem.message);
  }
  return text;
}

} // namespace dwe::content::testing
