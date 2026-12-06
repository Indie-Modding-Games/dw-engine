#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptStoryApiNames.hpp>
#include <ScriptStructuring.hpp>
#include <TestSkip.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "LuaParity.hpp"
#include "RandomListing.hpp"
#include "YamlListing.hpp"
#include "story_lua_harness.hpp"

// Random listings convert to Lua and every section runs in Lua as the listing runs.

namespace {

using lua_parity::checkRunsLikeTheListing;
using lua_parity::compiled;
using lua_parity::hasJumpStatement;
using lua_parity::LuaModule;
using lua_parity::testName;
using yaml_listing::RandomListing;
using yaml_listing::YamlListing;

// How many random listings a parity run builds, in how many worlds each section runs, and with what
// limits.
struct ParityRun {
  int rounds = 0;
  std::uint32_t seeds = 0;
  story_lua::RunLimits limits;
};

// What every commit runs, in about 5 seconds. Compared with FullParity it no longer covers:
// - shapes and worlds past the first 120 listings and 4 worlds of each (the seed is the same, so
// these are a prefix);
// - a loop that makes a call less often than about every 25 listing steps: it is cut before
// EventLimit calls, and
//   two such cut runs are compared only on the calls both made, so a difference after the shorter
//   cut, or a Lua run that is cut where the reference would still go on, is not seen.
constexpr ParityRun FastParity{.rounds = 120, .seeds = 4, .limits = story_lua::FastLimits};
// The whole check, run when DWE_FULL_PARITY is set: every loop with a call reaches EventLimit
// calls, and cut runs must match call for call. Several minutes.
constexpr ParityRun FullParity{.rounds = 300, .seeds = 8, .limits = story_lua::FullLimits};

// Whether the listing structured; if it did, it converts and runs like the listing.
bool convertsAndRuns(const YamlListing& builder, const ParityRun& run) {
  const auto listing = builder.read();
  REQUIRE_MESSAGE(listing.has_value(), (listing ? std::string{} : listing.error().message));
  const auto structured = dwe::formats::script::structureScript(*listing);
  if (!structured) {
    return false; // flow that does not build, such as a call to the middle of an IF chain
  }
  const LuaModule module =
      compiled(dwe::formats::script::emitLuaModule(*listing, *structured, testName));
  CHECK_FALSE(hasJumpStatement(module.code));
  CHECK_FALSE(dwe::formats::script::forbiddenWordIn(module.code).has_value());
  // The listing's words for the player and the variables never reach the Lua.
  CHECK_FALSE(module.code.contains("TAMER"));
  CHECK_FALSE(module.code.contains("pstat"));
  checkRunsLikeTheListing(*listing, module, run.seeds, run.limits);
  return true;
}

void checkRandomListings(const ParityRun& run) {
  story_lua::Random random{4242};
  std::size_t converted = 0;
  const int rounds = run.rounds;
  for (int round = 0; round < rounds; ++round) {
    CAPTURE(round);
    const std::uint32_t count = 4 + random.next(16);
    converted += convertsAndRuns(RandomListing{random, count}.build(), run) ? 1 : 0;
  }
  MESSAGE("listings converted and run: ", converted, " of ", rounds);
  CHECK(converted > static_cast<std::size_t>(rounds) * 9 / 10);
}

} // namespace

TEST_CASE("every section of a random listing runs in Lua as the listing runs") {
  checkRandomListings(FastParity);
}

TEST_CASE(
    "every section of a random listing runs in Lua as the listing runs with the full limits") {
  const char* full = std::getenv("DWE_FULL_PARITY");
  if (full == nullptr || *full == '\0') {
    dwe::test_support::skipCase("DWE_FULL_PARITY is not set: skipping the full parity run");
    return;
  }
  checkRandomListings(FullParity);
}
