#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace dwe::content {

// The files a CUE sheet names that are not next to it; nothing for any other image.
[[nodiscard]] std::vector<std::string> missingCueFiles(const std::filesystem::path& image);

} // namespace dwe::content
