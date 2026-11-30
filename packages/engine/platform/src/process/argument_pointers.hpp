#pragma once

#include <span>
#include <string>
#include <vector>

namespace dwe::platform {

// The arguments as the null-terminated array of C strings a program is started with.
std::vector<const char*> argumentPointers(std::span<const std::string> arguments);

} // namespace dwe::platform
