#pragma once

#include <filesystem>

namespace dwe::platform {

// A path from the UTF-8 text SDL gives; a char path would read it in the ANSI code page on Windows.
std::filesystem::path pathFromUtf8(const char* text);

} // namespace dwe::platform
