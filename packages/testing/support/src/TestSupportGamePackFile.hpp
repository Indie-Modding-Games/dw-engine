#pragma once

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace dwe::test_support {

// The text of a file of the game pack's sources, for the test targets that define DWE_GAME_PACK.
inline std::string readGamePackFile(std::string_view path) {
  std::ifstream stream{std::filesystem::path{DWE_GAME_PACK} / path, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

} // namespace dwe::test_support
