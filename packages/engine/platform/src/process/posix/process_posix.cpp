#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../argument_pointers.hpp"
#include "../process_backend.hpp"
#include "file_descriptor.hpp"
#include "spawn_actions.hpp"

namespace dwe::platform {
namespace {

constexpr const char* NullDevice = "/dev/null";
// A program ended by a signal leaves this plus the signal's number, as shells report it.
constexpr int SignalExitCodeBase = 128;
// The code of a program whose status cannot be read: never taken for a success.
constexpr int UnreadableExitCode = -1;

int exitCodeOf(int status) {
  return WIFEXITED(status) ? WEXITSTATUS(status) : SignalExitCodeBase + WTERMSIG(status);
}

class PosixProcess final : public ProcessBackend {
public:
  PosixProcess(pid_t pid, FileDescriptor output) : pid_{pid}, output_{std::move(output)} {}
  PosixProcess(const PosixProcess&) = delete;
  PosixProcess& operator=(const PosixProcess&) = delete;
  PosixProcess(PosixProcess&&) = delete;
  PosixProcess& operator=(PosixProcess&&) = delete;
  ~PosixProcess() override { endIfRunning(); }

  std::optional<int> wait(WaitMode mode) override {
    if (!exitCode_) {
      int status = 0;
      pid_t done = 0;
      do {
        done = waitpid(pid_, &status, mode == WaitMode::Block ? 0 : WNOHANG);
      } while (done < 0 && errno == EINTR);
      if (done == pid_) {
        exitCode_ = exitCodeOf(status);
      } else if (done < 0) {
        exitCode_ = UnreadableExitCode;
      }
    }
    return exitCode_;
  }

  void kill() override {
    if (!exitCode_) {
      ::kill(pid_, SIGKILL);
    }
  }

  void makeNonBlocking() override {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg): POSIX's fcntl.
    fcntl(output_.get(), F_SETFL, fcntl(output_.get(), F_GETFL) | O_NONBLOCK);
  }

  OutputChunk read(std::span<char> buffer) override {
    if (output_.get() < 0) {
      return {.size = 0, .ended = true};
    }
    for (;;) {
      const ssize_t read = ::read(output_.get(), buffer.data(), buffer.size());
      if (read > 0) {
        return {.size = static_cast<std::size_t>(read), .ended = false};
      }
      if (read < 0 && errno == EINTR) {
        continue;
      }
      // Nothing yet in a non-blocking pipe, or the end (or an error) for good.
      return {.size = 0, .ended = read >= 0 || (errno != EAGAIN && errno != EWOULDBLOCK)};
    }
  }

  core::Result<ProcessResult> readAll() override {
    ProcessResult result;
    std::array<char, OutputChunk::Capacity> chunk{};
    for (;;) {
      const OutputChunk read = this->read(chunk);
      result.output.append(chunk.data(), read.size);
      if (read.ended) {
        break;
      }
    }
    result.exitCode = wait(WaitMode::Block).value_or(result.exitCode);
    return result;
  }

private:
  pid_t pid_;
  FileDescriptor output_;
  std::optional<int> exitCode_;
};

} // namespace

core::Result<std::unique_ptr<ProcessBackend>>
ProcessBackend::start(std::span<const std::string> arguments, ErrorOutput errors) {
  std::array<int, 2> ends{-1, -1};
  if (pipe2(ends.data(), O_CLOEXEC) != 0) {
    return startFailure(arguments, std::strerror(errno));
  }
  FileDescriptor output{ends[0]};
  FileDescriptor input{ends[1]};

  SpawnActions actions;
  actions.openForReading(STDIN_FILENO, NullDevice);
  actions.duplicate(input.get(), STDOUT_FILENO);
  if (errors == ErrorOutput::Merged) {
    actions.duplicate(input.get(), STDERR_FILENO);
  }
  if (actions.error() != 0) {
    return startFailure(arguments, std::strerror(actions.error()));
  }
  const std::vector<const char*> argv = argumentPointers(arguments);
  pid_t pid = -1;
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): posix_spawn never writes the arguments.
  auto* const argumentArray = const_cast<char* const*>(argv.data());
  const int result =
      posix_spawn(&pid, arguments.front().c_str(), actions.get(), nullptr, argumentArray, environ);
  input.close();
  if (result != 0) {
    return startFailure(arguments, std::strerror(result));
  }
  return std::make_unique<PosixProcess>(pid, std::move(output));
}

} // namespace dwe::platform
