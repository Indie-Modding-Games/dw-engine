// The player's screenshots (apps/docs/modules/apps/game.md, «Screenshots»).

#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <ctime>
#include <filesystem>
#include <fstream>

#include "ScreenshotTaker.hpp"

namespace dwe::app {

TEST_CASE("a screenshot is named after the time and numbered when that name is taken") {
  const test_support::TempFolder folder;
  std::tm local{};
  local.tm_year = 126;
  local.tm_mon = 11;
  local.tm_mday = 12;
  local.tm_hour = 9;
  local.tm_min = 5;
  local.tm_sec = 7;
  const std::filesystem::path first = screenshotPath(folder.path(), local);
  CHECK(first.filename() == "dwe-20261212-090507.png");
  std::ofstream{first} << "png";
  CHECK(screenshotPath(folder.path(), local).filename() == "dwe-20261212-090507-2.png");
}

} // namespace dwe::app
