#pragma once

// The precompiled header of every target (DWE_PCH, DweBuildSpeed.cmake): the standard headers most
// sources include, and glm where the target sees it. Sources still include what they use; a build
// with DWE_PCH=OFF checks that.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <ostream>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#if __has_include(<glm/glm.hpp>)
#include <glm/glm.hpp>
#endif

namespace dwe::precompiled {

// std::format's engine is a template in libc++ (std::vformat<void>), instantiated again in every
// source that formats something. Instantiated here once, the precompiled header hands it to every
// source of the target.
inline std::string formatOnce(std::string_view text, std::format_args arguments) {
  return std::vformat(text, arguments);
}

} // namespace dwe::precompiled
