#pragma once

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

// A text checked line by line against a golden file. DWE_UPDATE_GOLDEN=1 writes the text as the new
// golden file instead, to look at in the diff.
namespace battle_test {

inline std::string goldenText(const std::filesystem::path& path) {
  std::ifstream file{path, std::ios::binary};
  std::ostringstream text;
  text << file.rdbuf();
  return text.str();
}

inline bool updatingGolden() {
  const char* value = std::getenv("DWE_UPDATE_GOLDEN");
  return value != nullptr && std::string_view{value} == "1";
}

inline void writeGolden(const std::filesystem::path& path, const std::string& text) {
  std::filesystem::create_directories(path.parent_path());
  std::ofstream{path, std::ios::binary} << text;
  MESSAGE("wrote the golden file ", path.string());
}

inline std::vector<std::string> linesOf(const std::string& text) {
  std::vector<std::string> lines;
  std::istringstream stream{text};
  for (std::string line; std::getline(stream, line);) {
    lines.push_back(line);
  }
  return lines;
}

// Checks every line of `actual` against the golden file, naming the first lines that differ.
inline void checkAgainstGolden(const std::filesystem::path& path, const std::string& actual) {
  if (updatingGolden()) {
    writeGolden(path, actual);
  }
  const std::vector<std::string> golden = linesOf(goldenText(path));
  const std::vector<std::string> lines = linesOf(actual);
  REQUIRE_FALSE(golden.empty());
  CHECK(lines.size() == golden.size());
  constexpr std::size_t MaxReported = 5;
  std::size_t reported = 0;
  for (std::size_t i = 0; i < std::min(lines.size(), golden.size()) && reported < MaxReported;
       ++i) {
    if (lines[i] != golden[i]) {
      INFO(path.filename().string(), " line ", i + 1);
      CHECK(lines[i] == golden[i]);
      ++reported;
    }
  }
}

} // namespace battle_test
