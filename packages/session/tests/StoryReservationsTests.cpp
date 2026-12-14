#include <FileSystem.hpp>
#include <StoryReservations.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "session_fixture.hpp"

using dwe::session::parseStoryClaims;
using dwe::session::StoryClaim;
using dwe::session::StoryClaimKind;
using dwe::session::storyClaimOverlaps;
using dwe::session::testing::errorOf;

TEST_CASE("packs claim story state by ranges and two claims of the same numbers are told") {
  auto first = parseStoryClaims("first", "triggers: [[717, 788], 900]\nvariables: [[9, 14]]\n");
  REQUIRE_MESSAGE(first.has_value(), errorOf(first));
  REQUIRE(first->size() == 3);
  CHECK((*first)[0].kind == StoryClaimKind::Trigger);
  CHECK((*first)[0].first == 717);
  CHECK((*first)[0].last == 788);
  CHECK((*first)[1].first == 900);
  CHECK((*first)[1].last == 900);
  CHECK((*first)[2].kind == StoryClaimKind::Variable);

  auto second = parseStoryClaims("second", "triggers: [[780, 800]]\nwide_registers: [[0, 3]]\n");
  REQUIRE(second.has_value());
  std::vector<StoryClaim> claims = *first;
  claims.insert(claims.end(), second->begin(), second->end());
  const std::vector<std::string> overlaps = storyClaimOverlaps(claims);
  REQUIRE(overlaps.size() == 1);
  CHECK(overlaps[0].find("'first' and 'second'") != std::string::npos);
  CHECK(overlaps[0].find("triggers 780-788") != std::string::npos);

  CHECK_FALSE(parseStoryClaims("bad", "triggers: [[10, 5]]\n").has_value());
  CHECK_FALSE(parseStoryClaims("bad", "flags: [1]\n").has_value());
}

TEST_CASE("each mounted pack's claims are read from its own file") {
  dwe::assets::MemoryFileSystem memory;
  memory.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
  memory.addFile("one/pack.yaml", "id: one\nversion: 1.0.0\nlayer: mods\napi: \"1.x\"\n");
  memory.addFile("one/story/reserved.yaml", "variables: [[9, 14]]\n");
  memory.addFile("two/pack.yaml", "id: two\nversion: 1.0.0\nlayer: mods\napi: \"1.x\"\n");
  memory.addFile("two/story/reserved.yaml", "variables: [12]\n");
  const std::vector<dwe::assets::PackLocation> packs{
      {.fileSystem = &memory, .root = "base", .origin = dwe::assets::PackOrigin::Engine},
      {.fileSystem = &memory, .root = "one"},
      {.fileSystem = &memory, .root = "two"}};
  auto files = dwe::assets::VirtualFileSystem::mount(packs);
  REQUIRE_MESSAGE(files.has_value(), errorOf(files));
  auto claims = dwe::session::readStoryClaims(*files);
  REQUIRE_MESSAGE(claims.has_value(), errorOf(claims));
  REQUIRE(claims->size() == 2);
  const std::vector<std::string> overlaps = storyClaimOverlaps(*claims);
  REQUIRE(overlaps.size() == 1);
  CHECK(overlaps[0].find("variables 12-12") != std::string::npos);
}
