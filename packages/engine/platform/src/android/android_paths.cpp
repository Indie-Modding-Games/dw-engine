#include <dwe/platform/app_folders.hpp>
#include <dwe/platform/process.hpp>

#include <SDL3/SDL.h>
#include <dlfcn.h>

#include <format>
#include <string>

#include "../system_paths.hpp"
#include "../utf8_path.hpp"

namespace dwe::platform {
namespace {

// Android only runs programs from the app's native library folder, named as libraries.
constexpr std::string_view PackagedProgramName = "lib{}.so";

} // namespace

std::optional<std::filesystem::path> systemProgramFolder() {
  Dl_info library{};
  if (dladdr(reinterpret_cast<void*>(&systemProgramFolder), &library) != 0 &&
      library.dli_fname != nullptr) {
    return std::filesystem::path{library.dli_fname}.parent_path();
  }
  return std::nullopt;
}

std::optional<std::string> packagedProgramFileName(std::string_view program) {
  return std::vformat(PackagedProgramName, std::make_format_args(program));
}

std::optional<std::filesystem::path> androidFilesFolder() {
  const char* folder = SDL_GetAndroidInternalStoragePath();
  if (folder == nullptr) {
    return std::nullopt;
  }
  return pathFromUtf8(folder);
}

} // namespace dwe::platform
