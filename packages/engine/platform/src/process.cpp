#include <dwe/core/message.hpp>
#include <dwe/platform/process.hpp>

#include <SDL3/SDL.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "messages.hpp"

#ifdef __ANDROID__
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

extern char** environ;
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>

#include <cstring>
#include <system_error>
#endif

namespace dwe::platform {
namespace {

#ifdef _WIN32
constexpr std::string_view ExecutableExtension = ".exe";
#else
constexpr std::string_view ExecutableExtension;
#endif

// How a started program's standard error goes: to this program's, or into its own output.
enum class ErrorOutput : std::uint8_t { Inherited, Merged };

// What a read of a program's output gave: bytes, and whether the output has ended (nothing more
// will come).
struct OutputChunk {
  std::size_t size = 0;
  bool ended = false;
};

} // namespace

// A started program. SDL runs the programs of the desktop systems; Android has no SDL process
// support ("That operation is not supported"), so there the program is started with posix_spawn and
// read through a pipe.
#ifdef __ANDROID__

struct ChildProcessHandle {
  pid_t pid = -1;
  int output = -1;
  // Set once the program is reaped.
  std::optional<int> exitCode;
};

namespace {

using Handle = std::unique_ptr<ChildProcessHandle, ChildProcessDeleter>;

// The code a finished program leaves: its own, or 128 plus the signal that ended it.
int exitCodeOf(int status) {
  return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

bool waitProcess(ChildProcessHandle& process, bool block, int* code) {
  if (!process.exitCode) {
    int status = 0;
    pid_t done = 0;
    do {
      done = waitpid(process.pid, &status, block ? 0 : WNOHANG);
    } while (done < 0 && errno == EINTR);
    if (done == process.pid) {
      process.exitCode = exitCodeOf(status);
    } else if (done < 0) {
      // The program is gone but its status cannot be read: never taken for a success.
      process.exitCode = -1;
    }
  }
  if (process.exitCode && code != nullptr) {
    *code = *process.exitCode;
  }
  return process.exitCode.has_value();
}

void killProcess(ChildProcessHandle& process) {
  if (!process.exitCode) {
    ::kill(process.pid, SIGKILL);
  }
}

void makeNonBlocking(ChildProcessHandle& process) {
  fcntl(process.output, F_SETFL, fcntl(process.output, F_GETFL) | O_NONBLOCK);
}

OutputChunk readOutput(ChildProcessHandle& process, char* buffer, std::size_t capacity) {
  if (process.output < 0) {
    return {.size = 0, .ended = true};
  }
  for (;;) {
    const ssize_t read = ::read(process.output, buffer, capacity);
    if (read > 0) {
      return {.size = static_cast<std::size_t>(read), .ended = false};
    }
    if (read < 0 && errno == EINTR) {
      continue;
    }
    // Nothing for now (a non-blocking pipe with nothing in it), or ever (the end, or an error).
    return {.size = 0, .ended = !(read < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))};
  }
}

core::Result<Handle> startProcess(std::span<const std::string> arguments, ErrorOutput errors) {
  const auto failure = [&](const char* reason) {
    return core::fail(core::formatMessage(messages::CannotStartProcess, arguments.front(), reason));
  };
  std::array<int, 2> pipes{-1, -1};
  if (pipe2(pipes.data(), O_CLOEXEC) != 0) {
    return failure(std::strerror(errno));
  }
  std::vector<char*> argv;
  argv.reserve(arguments.size() + 1);
  for (const std::string& argument : arguments) {
    argv.push_back(const_cast<char*>(argument.c_str()));
  }
  argv.push_back(nullptr);

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
  posix_spawn_file_actions_adddup2(&actions, pipes[1], STDOUT_FILENO);
  if (errors == ErrorOutput::Merged) {
    posix_spawn_file_actions_adddup2(&actions, pipes[1], STDERR_FILENO);
  }
  pid_t pid = -1;
  const int result =
      posix_spawn(&pid, arguments.front().c_str(), &actions, nullptr, argv.data(), environ);
  posix_spawn_file_actions_destroy(&actions);
  close(pipes[1]);
  if (result != 0) {
    close(pipes[0]);
    return failure(std::strerror(result));
  }
  return Handle{new ChildProcessHandle{.pid = pid, .output = pipes[0]}};
}

core::Result<ProcessResult> readAll(ChildProcessHandle& process) {
  ProcessResult result;
  std::array<char, 4096> chunk{};
  for (;;) {
    const OutputChunk read = readOutput(process, chunk.data(), chunk.size());
    result.output.append(chunk.data(), read.size);
    if (read.ended) {
      break;
    }
  }
  waitProcess(process, true, &result.exitCode);
  return result;
}

} // namespace

void ChildProcessDeleter::operator()(ChildProcessHandle* process) const {
  // A program still running is ended first: it never outlives its ChildProcess.
  if (!waitProcess(*process, false, nullptr)) {
    killProcess(*process);
    waitProcess(*process, true, nullptr);
  }
  if (process->output >= 0) {
    close(process->output);
  }
  delete process;
}

#else // SDL's processes

struct ChildProcessHandle {
  SDL_Process* process = nullptr;
};

namespace {

using Handle = std::unique_ptr<ChildProcessHandle, ChildProcessDeleter>;

// SDL takes the arguments as a null-terminated array of C strings.
std::vector<const char*> argumentPointers(std::span<const std::string> arguments) {
  std::vector<const char*> pointers;
  pointers.reserve(arguments.size() + 1);
  for (const std::string& argument : arguments) {
    pointers.push_back(argument.c_str());
  }
  pointers.push_back(nullptr);
  return pointers;
}

// The program's own properties, destroyed when they are no longer needed.
class ProcessProperties {
public:
  ProcessProperties() : id_(SDL_CreateProperties()) {}
  ProcessProperties(const ProcessProperties&) = delete;
  ProcessProperties& operator=(const ProcessProperties&) = delete;
  ProcessProperties(ProcessProperties&&) = delete;
  ProcessProperties& operator=(ProcessProperties&&) = delete;
  ~ProcessProperties() {
    if (id_ != 0) {
      SDL_DestroyProperties(id_);
    }
  }

  [[nodiscard]] SDL_PropertiesID id() const { return id_; }

private:
  SDL_PropertiesID id_;
};

bool waitProcess(ChildProcessHandle& process, bool block, int* code) {
  int ignored = 0;
  return SDL_WaitProcess(process.process, block, code != nullptr ? code : &ignored);
}

void killProcess(ChildProcessHandle& process) {
  SDL_KillProcess(process.process, true);
}

void makeNonBlocking(ChildProcessHandle& /*process*/) {}

OutputChunk readOutput(ChildProcessHandle& process, char* buffer, std::size_t capacity) {
  SDL_IOStream* output = SDL_GetProcessOutput(process.process);
  if (output == nullptr) {
    return {.size = 0, .ended = true};
  }
  const std::size_t read = SDL_ReadIO(output, buffer, capacity);
  if (read > 0) {
    return {.size = read, .ended = false};
  }
  // Nothing more for now (not ready), or ever (the end, or an error that ends it as well).
  return {.size = 0, .ended = SDL_GetIOStatus(output) != SDL_IO_STATUS_NOT_READY};
}

core::Result<Handle> startProcess(std::span<const std::string> arguments, ErrorOutput errors) {
  const ProcessProperties properties;
  if (properties.id() == 0) {
    return core::fail(
        core::formatMessage(messages::CannotStartProcess, arguments.front(), SDL_GetError()));
  }
  std::vector<const char*> pointers = argumentPointers(arguments);
  SDL_SetPointerProperty(properties.id(), SDL_PROP_PROCESS_CREATE_ARGS_POINTER,
                         static_cast<void*>(pointers.data()));
  SDL_SetNumberProperty(properties.id(), SDL_PROP_PROCESS_CREATE_STDIN_NUMBER,
                        SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(properties.id(), SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,
                        SDL_PROCESS_STDIO_APP);
  if (errors == ErrorOutput::Merged) {
    SDL_SetBooleanProperty(properties.id(), SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
  } else {
    SDL_SetNumberProperty(properties.id(), SDL_PROP_PROCESS_CREATE_STDERR_NUMBER,
                          SDL_PROCESS_STDIO_INHERITED);
  }
  SDL_Process* process = SDL_CreateProcessWithProperties(properties.id());
  if (process == nullptr) {
    return core::fail(
        core::formatMessage(messages::CannotStartProcess, arguments.front(), SDL_GetError()));
  }
  return Handle{new ChildProcessHandle{.process = process}};
}

core::Result<ProcessResult> readAll(ChildProcessHandle& process) {
  std::size_t size = 0;
  int exitCode = 0;
  // Reads everything the program writes and waits for it to end.
  const std::unique_ptr<void, decltype(&SDL_free)> output{
      SDL_ReadProcess(process.process, &size, &exitCode), &SDL_free};
  if (!output) {
    std::string error = SDL_GetError();
    // The program may still be running: end it and wait for it, so it never outlives the call.
    killProcess(process);
    waitProcess(process, true, nullptr);
    return core::fail(std::move(error));
  }
  return ProcessResult{.exitCode = exitCode,
                       .output = std::string{static_cast<const char*>(output.get()), size}};
}

} // namespace

void ChildProcessDeleter::operator()(ChildProcessHandle* process) const {
  // A program still running is ended first: it never outlives its ChildProcess.
  if (!waitProcess(*process, false, nullptr)) {
    killProcess(*process);
    waitProcess(*process, true, nullptr);
  }
  SDL_DestroyProcess(process->process);
  delete process;
}

#endif

core::Result<ProcessResult> runProcess(std::span<const std::string> arguments) {
  if (arguments.empty()) {
    return core::fail(std::string{messages::NoProgram});
  }
  auto process = startProcess(arguments, ErrorOutput::Inherited);
  if (!process) {
    return std::unexpected{process.error()};
  }
  auto result = readAll(**process);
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
  auto process = startProcess(arguments, ErrorOutput::Merged);
  if (!process) {
    return std::unexpected{process.error()};
  }
  makeNonBlocking(**process);
  return ChildProcess{process->release()};
}

ChildProcess::ChildProcess(ChildProcessHandle* process) : process_{process} {}

ChildProcess::ChildProcess(ChildProcess&& other) noexcept = default;
ChildProcess& ChildProcess::operator=(ChildProcess&& other) noexcept = default;
ChildProcess::~ChildProcess() = default;

bool ChildProcess::drain() {
  if (outputEnded_ || !process_) {
    return true;
  }
  std::array<char, 4096> chunk{};
  for (;;) {
    const OutputChunk read = readOutput(*process_, chunk.data(), chunk.size());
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
    int code = 0;
    if (waitProcess(*process_, false, &code)) {
      exitCode_ = code;
    }
  }
  return exitCode_;
}

void ChildProcess::kill() {
  if (process_ && !exitCode_) {
    int code = 0;
    killProcess(*process_);
    waitProcess(*process_, true, &code);
    exitCode_ = code;
    outputEnded_ = true;
    pending_.clear();
  }
}

std::string executableFileName(std::string_view program) {
  return std::string{program} + std::string{ExecutableExtension};
}

core::Result<void> copyToFile(std::string_view source, const std::filesystem::path& target) {
  // SDL opens a file, and on Android also a content:// address (what the system's file picker
  // gives).
  SDL_IOStream* in = SDL_IOFromFile(std::string{source}.c_str(), "rb");
  if (in == nullptr) {
    return core::fail(std::format("cannot open {}: {}", source, SDL_GetError()));
  }
  std::error_code error;
  std::filesystem::create_directories(target.parent_path(), error);
  std::ofstream out{target, std::ios::binary | std::ios::trunc};
  if (!out) {
    SDL_CloseIO(in);
    return core::fail(std::format("cannot write {}", target.string()));
  }
  std::vector<char> buffer(std::size_t{1} << 20);
  for (;;) {
    const std::size_t read = SDL_ReadIO(in, buffer.data(), buffer.size());
    if (read == 0) {
      break;
    }
    out.write(buffer.data(), static_cast<std::streamsize>(read));
  }
  const bool complete = SDL_GetIOStatus(in) == SDL_IO_STATUS_EOF;
  SDL_CloseIO(in);
  out.flush();
  if (!complete || !out) {
    return core::fail(std::format("cannot copy {} to {}", source, target.string()));
  }
  return {};
}

std::optional<std::filesystem::path> androidFilesFolder() {
#ifdef __ANDROID__
  const char* folder = SDL_GetAndroidInternalStoragePath();
  if (folder != nullptr) {
    return std::filesystem::path{std::u8string{reinterpret_cast<const char8_t*>(folder)}};
  }
#endif
  return std::nullopt;
}

core::Result<std::filesystem::path> executableFolder() {
#ifdef __APPLE__
  // In an application bundle SDL gives Contents/Resources, not the program's own folder
  // (Contents/MacOS), where dwx is and next to which the team's packs are looked for.
  std::uint32_t size = 0;
  _NSGetExecutablePath(nullptr, &size);
  std::string program(size, '\0');
  if (_NSGetExecutablePath(program.data(), &size) == 0) {
    program.resize(std::strlen(program.c_str()));
    std::error_code error;
    const auto resolved = std::filesystem::weakly_canonical(std::filesystem::path{program}, error);
    if (!error) {
      return resolved.parent_path();
    }
  }
#endif
#ifdef __ANDROID__
  // An app has no executable of its own: the folder of its native libraries is where the program's
  // files are (dwx goes there as libdwx.so, the one place Android lets an app run a program from).
  Dl_info library{};
  if (dladdr(reinterpret_cast<void*>(&executableFolder), &library) != 0 &&
      library.dli_fname != nullptr) {
    return std::filesystem::path{library.dli_fname}.parent_path();
  }
#endif
  const char* folder = SDL_GetBasePath();
  if (folder == nullptr) {
    return core::fail(core::formatMessage(messages::NoExecutableFolder, SDL_GetError()));
  }
  // SDL gives UTF-8, which a path only reads as such from char8_t (on Windows a char path is the
  // ANSI code page), and ends it with a separator, which would leave the path without a file name.
  const std::filesystem::path path{std::u8string{reinterpret_cast<const char8_t*>(folder)}};
  return path.has_filename() ? path : path.parent_path();
}

} // namespace dwe::platform
