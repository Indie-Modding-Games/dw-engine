#pragma once

#include <filesystem>
#include <optional>

namespace dwe::platform {

// The program's folder where the system knows it better than SDL's base path does; nothing
// elsewhere.
std::optional<std::filesystem::path> systemProgramFolder();

} // namespace dwe::platform
