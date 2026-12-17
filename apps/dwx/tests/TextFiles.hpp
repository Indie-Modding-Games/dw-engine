#pragma once

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::dwx::testing {

// A whole file as text ("" when it cannot be read).
inline std::string readText(const std::filesystem::path& file) {
  std::ifstream stream{file, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, {}};
}

// Whether one of the texts contains this one.
inline bool mentions(const std::vector<std::string>& texts, std::string_view text) {
  return std::ranges::any_of(texts,
                             [text](const std::string& each) { return each.contains(text); });
}

} // namespace dwe::dwx::testing
