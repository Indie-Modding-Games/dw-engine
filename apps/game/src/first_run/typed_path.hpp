#pragma once

#include <filesystem>
#include <string_view>

namespace dwe::app::first_run {

// The path as typed, pasted or dropped: without surrounding spaces, the quotes a file manager adds
// or a file:// scheme, and with a leading ~ as the home folder.
[[nodiscard]] std::filesystem::path typedPath(std::string_view text);

} // namespace dwe::app::first_run
