#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <vector>

#include "loop/BlackBox.hpp"

namespace {

using dwe::app::BlackBox;

std::vector<std::string> linesOf(const std::filesystem::path& path) {
  std::ifstream file{path};
  std::vector<std::string> lines;
  for (std::string line; std::getline(file, line);) {
    lines.push_back(line);
  }
  return lines;
}

} // namespace

TEST_CASE("the black box keeps every line with its time and begins again with each run") {
  const auto path = std::filesystem::temp_directory_path() / "dwe-black-box-test.log";
  {
    BlackBox box{path};
    box.note("map=first");
  }
  {
    BlackBox box{path};
    box.note("map=twna01 mode=field");
    box.note("map=twna02 mode=battle");
  }
  const auto lines = linesOf(path);
  REQUIRE(lines.size() == 2);
  CHECK(std::regex_match(lines[0], std::regex{R"(\d\d:\d\d:\d\d map=twna01 mode=field)"}));
  CHECK(lines[1].ends_with(" map=twna02 mode=battle"));
  std::filesystem::remove(path);
}

TEST_CASE("the black box wants a line every five seconds") {
  BlackBox box{std::filesystem::temp_directory_path() / "dwe-black-box-due.log"};
  CHECK(box.due(1.0));
  CHECK_FALSE(box.due(5.9));
  CHECK(box.due(6.0));
}
