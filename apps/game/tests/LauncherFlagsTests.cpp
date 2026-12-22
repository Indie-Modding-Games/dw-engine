#include <doctest/doctest.h>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "options.hpp"

namespace {

using dwe::app::Options;

std::optional<Options> parse(std::vector<std::string> arguments) {
  arguments.insert(arguments.begin(), "dwe-game");
  std::vector<char*> pointers;
  pointers.reserve(arguments.size());
  for (std::string& argument : arguments) {
    pointers.push_back(argument.data());
  }
  return dwe::app::parseOptions(std::span<char* const>{pointers});
}

bool parsesAlone(std::string_view flag) {
  if (parse({std::string{flag}})) {
    return true;
  }
  const std::string value = flag == dwe::app::ContentOption ? "content" : "value";
  return parse({std::string{flag}, value}).has_value();
}

} // namespace

TEST_CASE("--launcher-flags asks for the options a launcher may pass") {
  const std::optional<Options> asked = parse({std::string{dwe::app::LauncherFlagsOption}});
  REQUIRE(asked);
  CHECK(asked->launcherFlags);
  CHECK_FALSE(parse({})->launcherFlags);
}

TEST_CASE("the game takes every option it tells a launcher it takes") {
  for (const std::string_view flag : dwe::app::LauncherFlags) {
    CAPTURE(flag);
    CHECK(parsesAlone(flag));
  }
}

TEST_CASE("the answer to --launcher-flags is the header and one option a line") {
  const std::string text = dwe::app::launcherFlagsText();
  std::string expected{dwe::app::LauncherFlagsHeader};
  for (const std::string_view flag : dwe::app::LauncherFlags) {
    expected.append("\n").append(flag);
  }
  CHECK(text == expected + "\n");
  CHECK(text.find("\n--species\n") != std::string::npos);
}

TEST_CASE("--mode names the game mode to start, never beside a saved game") {
  const std::optional<Options> cards = parse({"--mode", "cards"});
  REQUIRE(cards);
  CHECK(cards->mode == "cards");
  CHECK_FALSE(parse({})->mode);
  CHECK_FALSE(parse({"--mode", "Cards!"}));
  CHECK_FALSE(parse({"--mode", "cards", "--load", "slot_01"}));
  CHECK(parse({"--mode", "classic", "--new-game"}));
}
