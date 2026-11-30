#pragma once

#include <dwe/core/error.hpp>

#include <filesystem>
#include <string_view>

namespace dwe::platform {

// Copies a path, or on Android also a content:// address, to a file, creating the target's folder.
core::Result<void> copyToFile(std::string_view source, const std::filesystem::path& target);

} // namespace dwe::platform
