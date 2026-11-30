#pragma once

#include <dwe/core/error.hpp>
#include <dwe/platform/process.hpp>

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "error_output.hpp"
#include "output_chunk.hpp"
#include "wait_mode.hpp"

namespace dwe::platform {

// How the system starts and reads a program; process_sdl.cpp or posix/process_posix.cpp builds it.
class ProcessBackend {
public:
  static core::Result<std::unique_ptr<ProcessBackend>> start(std::span<const std::string> arguments,
                                                             ErrorOutput errors);

  ProcessBackend() = default;
  ProcessBackend(const ProcessBackend&) = delete;
  ProcessBackend& operator=(const ProcessBackend&) = delete;
  ProcessBackend(ProcessBackend&&) = delete;
  ProcessBackend& operator=(ProcessBackend&&) = delete;
  virtual ~ProcessBackend() = default;

  // Its exit code once it has ended.
  virtual std::optional<int> wait(WaitMode mode) = 0;
  virtual void kill() = 0;
  virtual void makeNonBlocking() = 0;
  virtual OutputChunk read(std::span<char> buffer) = 0;
  // Reads all its output and waits for it to end.
  virtual core::Result<ProcessResult> readAll() = 0;

  // Kills it and waits for it.
  std::optional<int> end();
  void endIfRunning();

protected:
  static std::unexpected<core::Error> startFailure(std::span<const std::string> arguments,
                                                   std::string_view reason);
};

} // namespace dwe::platform
