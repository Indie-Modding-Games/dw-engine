// The player's screenshots (apps/docs/modules/apps/game.md, «Screenshots»).

#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <vector>

#include "ScreenshotTaker.hpp"
#include "screenshot.hpp"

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

TEST_CASE("a frame knows how much of it is one colour") {
  rhi::CapturedImage frame{
      .width = 4, .height = 2, .pixels = std::vector<std::byte>(32, std::byte{255})};
  CHECK(commonestShare(frame) == doctest::Approx(1.0F));
  frame.pixels[0] = std::byte{0};
  frame.pixels[5] = std::byte{0};
  CHECK(commonestShare(frame) == doctest::Approx(0.75F));
  CHECK(commonestShare({}) == doctest::Approx(0.0F));
}

} // namespace dwe::app
