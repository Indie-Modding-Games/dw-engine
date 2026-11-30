#include <dwe/core/message.hpp>
#include <dwe/platform/process.hpp>

#include <SDL3/SDL.h>

#include <string>
#include <string_view>

#include "messages.hpp"
#include "system_paths.hpp"
#include "utf8_path.hpp"

namespace dwe::platform {
namespace {

#ifdef _WIN32
constexpr std::string_view ExecutableExtension = ".exe";
#else
constexpr std::string_view ExecutableExtension;
#endif

} // namespace

std::string executableFileName(std::string_view program) {
  return std::string{program} + std::string{ExecutableExtension};
}

core::Result<std::filesystem::path> executableFolder() {
  if (auto folder = systemProgramFolder()) {
    return *std::move(folder);
  }
  const char* folder = SDL_GetBasePath();
  if (folder == nullptr) {
    return core::fail(core::formatMessage(messages::NoExecutableFolder, SDL_GetError()));
  }
  // SDL ends it with a separator, which would leave the path without a file name.
  const std::filesystem::path path = pathFromUtf8(folder);
  return path.has_filename() ? path : path.parent_path();
}

} // namespace dwe::platform
