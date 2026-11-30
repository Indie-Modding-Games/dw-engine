#include <SDL3/SDL.h>

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "argument_pointers.hpp"
#include "process_backend.hpp"

namespace dwe::platform {
namespace {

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

class SdlProcess final : public ProcessBackend {
public:
  explicit SdlProcess(SDL_Process* process) : process_{process} {}
  SdlProcess(const SdlProcess&) = delete;
  SdlProcess& operator=(const SdlProcess&) = delete;
  SdlProcess(SdlProcess&&) = delete;
  SdlProcess& operator=(SdlProcess&&) = delete;
  ~SdlProcess() override {
    endIfRunning();
    SDL_DestroyProcess(process_);
  }

  std::optional<int> wait(WaitMode mode) override {
    int code = 0;
    if (!SDL_WaitProcess(process_, mode == WaitMode::Block, &code)) {
      return std::nullopt;
    }
    return code;
  }

  void kill() override { SDL_KillProcess(process_, true); }

  void makeNonBlocking() override {}

  OutputChunk read(std::span<char> buffer) override {
    SDL_IOStream* output = SDL_GetProcessOutput(process_);
    if (output == nullptr) {
      return {.size = 0, .ended = true};
    }
    const std::size_t read = SDL_ReadIO(output, buffer.data(), buffer.size());
    if (read > 0) {
      return {.size = read, .ended = false};
    }
    return {.size = 0, .ended = SDL_GetIOStatus(output) != SDL_IO_STATUS_NOT_READY};
  }

  core::Result<ProcessResult> readAll() override {
    std::size_t size = 0;
    int exitCode = 0;
    const std::unique_ptr<void, decltype(&SDL_free)> output{
        SDL_ReadProcess(process_, &size, &exitCode), &SDL_free};
    if (!output) {
      std::string error = SDL_GetError();
      end();
      return core::fail(std::move(error));
    }
    return ProcessResult{.exitCode = exitCode,
                         .output = std::string{static_cast<const char*>(output.get()), size}};
  }

private:
  SDL_Process* process_;
};

} // namespace

core::Result<std::unique_ptr<ProcessBackend>>
ProcessBackend::start(std::span<const std::string> arguments, ErrorOutput errors) {
  const ProcessProperties properties;
  if (properties.id() == 0) {
    return startFailure(arguments, SDL_GetError());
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
    return startFailure(arguments, SDL_GetError());
  }
  return std::make_unique<SdlProcess>(process);
}

} // namespace dwe::platform
