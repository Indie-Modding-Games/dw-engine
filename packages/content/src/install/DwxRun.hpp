#pragma once

#include <CoreError.hpp>
#include <PlatformProcess.hpp>

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dwe::content {

// One run of dwx as a child process, and the lines it said.
class DwxRun {
public:
  explicit DwxRun(std::filesystem::path dwx) : dwx_{std::move(dwx)} {}

  // Starts dwx with the arguments, forgetting what the last run said.
  core::Result<void> start(std::span<const std::string> arguments);
  [[nodiscard]] bool running() const { return process_.has_value(); }
  // The lines dwx said since the last call; output() keeps them all.
  std::vector<std::string> readLines();
  // dwx's exit code once it ended, which ends the run.
  std::optional<int> finished();
  void kill();
  [[nodiscard]] std::span<const std::string> output() const { return output_; }

private:
  std::filesystem::path dwx_;
  std::optional<platform::ChildProcess> process_;
  std::vector<std::string> output_;
};

} // namespace dwe::content
