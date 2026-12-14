// Walk as Rookie: the form a partner walks the field as (apps/docs/modules/apps/game.md,
// «Walk as Rookie»).

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <vector>

#include "WalkAsRookie.hpp"

namespace dwe::app {
namespace {

using game::evolution::Level;

Level levelOf(std::string_view species) {
  if (species == "baby") {
    return Level::Baby;
  }
  if (species == "rook" || species == "rook_b") {
    return Level::Rookie;
  }
  if (species == "champ") {
    return Level::Champion;
  }
  if (species == "ult") {
    return Level::Ultimate;
  }
  return Level::None;
}

std::vector<session::RememberedForm> lineOf(std::initializer_list<const char*> forms) {
  std::vector<session::RememberedForm> line;
  for (const char* form : forms) {
    line.push_back({.species = form, .stats = std::nullopt});
  }
  return line;
}

} // namespace

TEST_CASE("a partner past Rookie walks as the last Rookie of its line") {
  CHECK(walkFormOf("ult", lineOf({"baby", "rook", "champ"}), levelOf) ==
        std::optional<std::string>{"rook"});
  CHECK(walkFormOf("champ", lineOf({"rook", "rook_b"}), levelOf) ==
        std::optional<std::string>{"rook_b"});
}

TEST_CASE("a Rookie or younger, or a line with no Rookie, walks as itself") {
  CHECK_FALSE(walkFormOf("rook", lineOf({"baby"}), levelOf).has_value());
  CHECK_FALSE(walkFormOf("baby", {}, levelOf).has_value());
  CHECK_FALSE(walkFormOf("champ", lineOf({"baby"}), levelOf).has_value());
  CHECK_FALSE(walkFormOf("champ", lineOf({"rook"}), LevelOf{}).has_value());
}

} // namespace dwe::app
