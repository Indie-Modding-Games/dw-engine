#pragma once

#include <filesystem>

namespace dwe::content {

// Whether the path is a folder; false when it cannot be read.
[[nodiscard]] bool isFolder(const std::filesystem::path& path);

} // namespace dwe::content
