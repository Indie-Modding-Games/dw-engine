#include "install/DwxRun.hpp"

#include <FileSystem.hpp>

#include <utility>

namespace dwe::content {

core::Result<void> DwxRun::start(std::span<const std::string> arguments) {
  output_.clear();
  std::vector<std::string> command{assets::pathText(dwx_)};
  command.insert(command.end(), arguments.begin(), arguments.end());
  auto process = platform::ChildProcess::start(command);
  if (!process) {
    return std::unexpected{std::move(process.error())};
  }
  process_ = std::move(*process);
  return {};
}

std::vector<std::string> DwxRun::readLines() {
  if (!process_) {
    return {};
  }
  std::vector<std::string> lines = process_->readLines();
  output_.insert(output_.end(), lines.begin(), lines.end());
  return lines;
}

std::optional<int> DwxRun::finished() {
  const std::optional<int> code = process_ ? process_->exitCode() : std::nullopt;
  if (code) {
    process_.reset();
  }
  return code;
}

void DwxRun::kill() {
  if (process_) {
    process_->kill();
    process_.reset();
  }
}

} // namespace dwe::content
