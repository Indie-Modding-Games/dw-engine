#pragma once

#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <Ruleset.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <string_view>

namespace dwe::game::tournament::testing {

// The game pack's rules/original/tournament.yaml, as the ruleset hands it to the readers.
inline ruleset::Section originalTournamentSection() {
  const auto bytes = assets::DiskFileSystem{}.readFile(std::filesystem::path{DWE_GAME_PACK} /
                                                       "rules" / "original" / "tournament.yaml");
  REQUIRE(bytes);
  auto node = core::parseYaml(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  REQUIRE(node);
  return {.name = "tournament", .owner = "test", .file = "tournament.yaml", .node = *node};
}

} // namespace dwe::game::tournament::testing
