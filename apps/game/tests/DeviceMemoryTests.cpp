#include <doctest/doctest.h>

#include <array>
#include <optional>
#include <string>

#include "options.hpp"
#include "platform/DeviceMemory.hpp"

namespace dwe::app {

namespace {

std::optional<Options> phoneOf(std::string memory) {
  std::string game = "dwe-game";
  std::string option = "--phone-memory";
  std::array<char*, 3> arguments{game.data(), option.data(), memory.data()};
  return parseOptions(arguments);
}

} // namespace

TEST_CASE("Only a phone that says it has 3 GB or less is short of memory") {
  constexpr int ThreeGigabytes = 2800;
  constexpr int FourGigabytes = 3700;
  CHECK(isShort({.handheld = true, .mebibytes = ThreeGigabytes}));
  CHECK_FALSE(isShort({.handheld = true, .mebibytes = FourGigabytes}));
  CHECK_FALSE(isShort({.handheld = true, .mebibytes = 0}));
}

TEST_CASE("A computer is never short of memory") {
  CHECK_FALSE(isShort({.handheld = false, .mebibytes = 2000}));
  CHECK_FALSE(isShort({.handheld = false, .mebibytes = 0}));
}

TEST_CASE("--phone-memory makes the run one of a phone") {
  const auto options = phoneOf("2800");
  REQUIRE(options.has_value());
  CHECK(options->phoneMemory == 2800);
  CHECK(isShort(DeviceMemory::current(options->phoneMemory)));
  CHECK_FALSE(isShort(DeviceMemory::current(7400)));
  CHECK_FALSE(phoneOf("0").has_value());
  CHECK_FALSE(phoneOf("much").has_value());
}

} // namespace dwe::app
