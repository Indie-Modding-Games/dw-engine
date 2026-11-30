#pragma once

#include <dwe/core/error.hpp>

#include <filesystem>

namespace dwe::content {

// Writes the CUE sheet of a single-track raw image beside it.
core::Result<std::filesystem::path> writeRawImageCueSheet(const std::filesystem::path& image);

} // namespace dwe::content
