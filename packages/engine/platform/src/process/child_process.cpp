#include <dwe/core/message.hpp>
#include <dwe/platform/process.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../messages.hpp"
#include "process_backend.hpp"

namespace dwe::platform {

core::Result<ProcessResult> runProcess(std::span<const std::string> arguments) {
  if (arguments.empty()) {
    return core::fail(std::string{messages::NoProgram});
  }
  auto process = ProcessBackend::start(arguments, ErrorOutput::Inherited);
  if (!process) {
    return std::unexpected{process.error()};
  }
  auto result = (*process)->readAll();
  if (!result) {
    return core::fail(core::formatMessage(messages::CannotReadProcess, arguments.front(),
                                          result.error().message));
  }
  return result;
}

core::Result<ChildProcess> ChildProcess::start(std::span<const std::string> arguments) {
  if (arguments.empty()) {
    return core::fail(std::string{messages::NoProgram});
  }
  auto process = ProcessBackend::start(arguments, ErrorOutput::Merged);
  if (!process) {
    return std::unexpected{process.error()};
  }
  (*process)->makeNonBlocking();
  return ChildProcess{std::move(*process)};
}

ChildProcess::ChildProcess(std::unique_ptr<ProcessBackend> process)
    : process_{std::move(process)} {}

ChildProcess::ChildProcess(ChildProcess&& other) noexcept = default;
ChildProcess& ChildProcess::operator=(ChildProcess&& other) noexcept = default;
ChildProcess::~ChildProcess() = default;

bool ChildProcess::drain() {
  if (outputEnded_ || !process_) {
    return true;
  }
  std::array<char, OutputChunk::Capacity> chunk{};
  for (;;) {
    const OutputChunk read = process_->read(chunk);
    if (read.size > 0) {
      pending_.append(chunk.data(), read.size);
      continue;
    }
    outputEnded_ = read.ended;
    return outputEnded_;
  }
}

std::vector<std::string> ChildProcess::readLines() {
  const bool ended = drain();
  std::vector<std::string> lines;
  std::size_t start = 0;
  for (std::size_t end = pending_.find('\n'); end != std::string::npos;
       end = pending_.find('\n', start)) {
    std::string line = pending_.substr(start, end - start);
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    lines.push_back(std::move(line));
    start = end + 1;
  }
  pending_.erase(0, start);
  if (ended && !pending_.empty()) {
    lines.push_back(std::exchange(pending_, {}));
  }
  return lines;
}

std::optional<int> ChildProcess::exitCode() {
  if (!exitCode_ && process_ && outputEnded_ && pending_.empty()) {
    exitCode_ = process_->wait(WaitMode::Poll);
  }
  return exitCode_;
}

void ChildProcess::kill() {
  if (process_ && !exitCode_) {
    exitCode_ = process_->end().value_or(0);
    outputEnded_ = true;
    pending_.clear();
  }
}

} // namespace dwe::platform
