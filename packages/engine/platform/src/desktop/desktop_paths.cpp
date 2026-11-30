#include <dwe/platform/app_folders.hpp>
#include <dwe/platform/process.hpp>

#ifdef __APPLE__
#include <mach-o/dyld.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <system_error>
#endif

#include "../system_paths.hpp"

namespace dwe::platform {

std::optional<std::filesystem::path> systemProgramFolder() {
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
  return std::nullopt;
}

std::optional<std::string> packagedProgramFileName(std::string_view /*program*/) {
  return std::nullopt;
}

std::optional<std::filesystem::path> androidFilesFolder() {
  return std::nullopt;
}

} // namespace dwe::platform
