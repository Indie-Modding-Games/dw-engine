#pragma once

#include <dwe/core/error.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::platform {

class ProcessBackend;

struct ProcessResult {
  int exitCode = 0;
  std::string output;
};

// Runs arguments[0] with the rest as its arguments, no shell, and captures its standard output.
core::Result<ProcessResult> runProcess(std::span<const std::string> arguments);

// A program running beside this one whose merged output is read a line at a time, never waiting.
class ChildProcess {
public:
  static core::Result<ChildProcess> start(std::span<const std::string> arguments);

  ChildProcess(ChildProcess&& other) noexcept;
  ChildProcess& operator=(ChildProcess&& other) noexcept;
  ChildProcess(const ChildProcess&) = delete;
  ChildProcess& operator=(const ChildProcess&) = delete;
  ~ChildProcess();

  // The whole lines written since the last call, and the last one once the program has ended.
  std::vector<std::string> readLines();

  // Set once the program has ended and all its output has been read.
  [[nodiscard]] std::optional<int> exitCode();

  void kill();

private:
  explicit ChildProcess(std::unique_ptr<ProcessBackend> process);
  // True when the output has reached its end.
  bool drain();

  std::unique_ptr<ProcessBackend> process_;
  std::string pending_;
  bool outputEnded_ = false;
  std::optional<int> exitCode_;
};

// The program's name with the system's extension for programs (.exe on Windows).
[[nodiscard]] std::string executableFileName(std::string_view program);

// The name a program has when the system ships it as a native library (Android's lib<name>.so).
[[nodiscard]] std::optional<std::string> packagedProgramFileName(std::string_view program);

// The folder that holds the running executable, with no separator at its end.
core::Result<std::filesystem::path> executableFolder();

} // namespace dwe::platform
