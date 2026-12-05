#include <FieldRules.hpp>
#include <FieldScriptWarps.hpp>
#include <FileSystem.hpp>
#include <MapTable.hpp>
#include <NewGameStory.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ReachabilitySurvey.hpp"
#include "content_fixture.hpp"

// Which maps a player can get to from the start of a new game, and back, through the warps the
// field takes: the maps' warp tables and the scripts' map changes on stepping on a cell and on
// confirming on one (field/script_warps). apps/docs/reference/field.md, "Alcance de los mapas", has
// the counts and the exceptions.

using dwe::game::field::newGameTriggers;
using dwe::game::field::ScriptWarp;
using dwe::game::field::TriggerState;
using dwe::game::field::WarpVia;
using dwe::game::field::testing::ambiguousSources;
using dwe::game::field::testing::Exploration;
using dwe::game::field::testing::exploration;
using dwe::game::field::testing::MapCells;
using dwe::game::field::testing::mapCells;
using dwe::game::field::testing::mountContent;
using dwe::game::field::testing::NewGameWarps;
using dwe::game::field::testing::newGameWarps;
using dwe::game::field::testing::Reach;
using dwe::game::field::testing::reachFrom;
using dwe::game::field::testing::sourcesOf;
using dwe::game::field::testing::StoryWrites;
using dwe::game::field::testing::storyWrites;
using dwe::game::field::testing::WarpList;

namespace {

template <typename T>
std::string errorOf(const dwe::core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

// Measured on the US disc with dwx's field/script_warps (apps/docs/reference/field.md, "Alcance de
// los mapas"). A new game reaches few maps, all with a way back: the way on from mayo00 waits for
// trigger 203, which an NPC there sets. The opening's map is not among them: the field starts after
// the opening, with the triggers it sets.
constexpr std::array<std::string_view, 5> ExpectedNewGameMaps{"mayo00", "room08", "trai00",
                                                              "twna01", "twnb01"};
constexpr std::size_t ExpectedOpenReached = 236;
constexpr std::size_t ExpectedOpenWithWayBack = 233;
// What the vanilla policy decides on the disc (apps/docs/architecture/script-warps.md): no script
// warp goes through a recursion the extraction cut, and on the maps a new game reaches none is
// taken only by the policy nor hidden by an unstructured path. A change here changes what a new
// game can reach: report it before changing the number.
constexpr std::size_t ExpectedWarpsWithRecursion = 0;
// What runs the script warps of extractor version 5 (apps/docs/architecture/script-warps.md): every
// section that is not a cell's or an entry's is an NPC's, and the transport routine's 6 calls give
// one pick per table entry each.
constexpr std::size_t ExpectedTalkWarps = 100;
constexpr std::size_t ExpectedOtherWarps = 0;
constexpr std::size_t ExpectedTransportPicks = 36;
constexpr std::size_t ExpectedAllowedInNewGame = 0;
constexpr std::size_t ExpectedUnstructuredInNewGame = 0;
// The warps of the maps a new game reaches that the vanilla policy takes only because game code on
// their path (call_routine, call_digimon_routine, give_item, compare_date) may have written a
// trigger they test. Measured 2026-10-22: none. The disc has 37 warps with a forget term; the two
// on these maps (twna01 and room08, script 209, forget at 0x8a0) run from an NPC's section, which
// the field does not take.
constexpr std::size_t ExpectedForgetDependentInNewGame = 0;
// The cells and sections whose warps the vanilla policy takes from a new game go to more than one
// place, with none taken without the policy (the field takes the first and logs it): on every map,
// and on the maps a new game reaches. Measured 2026-10-22: none on the disc.
constexpr std::size_t ExpectedAmbiguousSources = 0;
constexpr std::size_t ExpectedAmbiguousInNewGame = 0;

// The maps that every warp of the scripts, whatever its condition, does not join to the rest.
enum class Exception : std::uint8_t { Unreached, WithoutWayBack };

struct MapException {
  std::string_view map;
  Exception kind;
  std::string_view reason;
};

constexpr std::array ExpectedExceptions{
    MapException{.map = "mgen14",
                 .kind = Exception::Unreached,
                 .reason = "unused (map.c: changeMap callers)"},
    MapException{.map = "mgen15",
                 .kind = Exception::Unreached,
                 .reason = "unused (map.c: changeMap callers)"},
    MapException{.map = "mgen16",
                 .kind = Exception::Unreached,
                 .reason = "unused (map.c: changeMap callers)"},
    MapException{.map = "miha03",
                 .kind = Exception::Unreached,
                 .reason =
                     "no known way (map.c: changeMap callers; script 49's call_routine 0x15 is "
                     "resetMapObjectAnimation, and the transport goes only to script_common.c: "
                     "BIRDRA_TRANSPORT_TARGETS 38, 70, 79, 93, 105, 119)"},
    MapException{.map = "yaka26",
                 .kind = Exception::Unreached,
                 .reason = "talk warp (script 63, section 5)"},
    MapException{.map = "icsa08",
                 .kind = Exception::WithoutWayBack,
                 .reason = "no warp leaves it (script 187)"},
    MapException{
        .map = "tend01", .kind = Exception::WithoutWayBack, .reason = "the ending (script 184)"},
    MapException{
        .map = "tend02", .kind = Exception::WithoutWayBack, .reason = "the ending (script 184)"},
};

void checkWarpCounts(std::span<const ScriptWarp> scriptWarps) {
  const auto countVia = [&scriptWarps](WarpVia via) {
    return static_cast<std::size_t>(std::ranges::count(scriptWarps, via, &ScriptWarp::via));
  };
  CHECK(countVia(WarpVia::Talk) == ExpectedTalkWarps);
  CHECK(countVia(WarpVia::Other) == ExpectedOtherWarps);
  CHECK(static_cast<std::size_t>(std::ranges::count_if(scriptWarps, [](const ScriptWarp& warp) {
          return warp.transport.has_value();
        })) == ExpectedTransportPicks);
}

void checkNewGameReach(const Reach& vanilla, const Reach& open, std::size_t mapsWithData) {
  MESSAGE("maps with data ", mapsWithData, "; a new game reaches ", vanilla.reached.size(), " (",
          vanilla.withWayBack.size(), " with a way back); every script warp reaches ",
          open.reached.size(), " (", open.withWayBack.size(), " with a way back)");
  CHECK(vanilla.reached == vanilla.withWayBack);
  CHECK(vanilla.withWayBack ==
        std::set<std::string>(ExpectedNewGameMaps.begin(), ExpectedNewGameMaps.end()));
  CHECK(vanilla.reached.contains("room08"));
  CHECK(open.reached.size() == ExpectedOpenReached);
  CHECK(open.withWayBack.size() == ExpectedOpenWithWayBack);
}

// Free exploration, through the field's own choice of places: every script warp's map, and the
// same way back.
void checkExploration(const Reach& explored, const Reach& open) {
  CHECK(explored.reached == open.reached);
  CHECK(explored.withWayBack == open.withWayBack);
  CHECK(explored.withWayBack.size() == ExpectedOpenWithWayBack);
}

// The triggers the warps a new game takes set on their way (sets_flags), written until nothing
// changes: they open no other map.
void checkStoryWrites(const StoryWrites& writes, const Reach& vanilla) {
  std::string writtenText;
  for (const auto& [trigger, set] : writes.written) {
    writtenText += std::format(" {}{}", set ? "+" : "-", trigger);
  }
  MESSAGE("the warps a new game takes write:", writtenText);
  CHECK(writes.reach.reached == vanilla.reached);
  CHECK(writes.reach.withWayBack == vanilla.withWayBack);
  // None: the opening's 54, 55 and 75 are set by the opening's warp, which the field's start skips.
  CHECK(writes.written.empty());
}

WarpList inVanilla(const WarpList& found, const Reach& vanilla) {
  WarpList kept;
  std::ranges::copy_if(found, std::back_inserter(kept), [&vanilla](const auto* warp) {
    return vanilla.reached.contains(warp->map);
  });
  return kept;
}

// What the vanilla policy decides: the warps whose path goes through a recursion the extraction
// cut, the ones of the maps a new game reaches that it takes only because the policy allows what
// is not known, and the ones there that no policy takes because their path is unstructured (exits
// the field's caution hides; parts (b) and S2).
void checkPolicy(const NewGameWarps& found, const Reach& vanilla) {
  CHECK_MESSAGE(found.withRecursion.size() == ExpectedWarpsWithRecursion,
                "script warps with a recursion term: ", found.withRecursion.size(),
                sourcesOf(found.withRecursion));
  const auto allowedInVanilla = inVanilla(found.allowed, vanilla);
  const auto unstructuredInVanilla = inVanilla(found.unstructured, vanilla);
  CHECK_MESSAGE(allowedInVanilla.size() == ExpectedAllowedInNewGame,
                "warps of the maps a new game reaches taken only by the unknown policy: ",
                allowedInVanilla.size(), sourcesOf(allowedInVanilla));
  CHECK_MESSAGE(
      unstructuredInVanilla.size() == ExpectedUnstructuredInNewGame,
      "warps of the maps a new game reaches not taken because their path is unstructured: ",
      unstructuredInVanilla.size(), sourcesOf(unstructuredInVanilla));
  const auto forgetInVanilla = inVanilla(found.forgetDependent, vanilla);
  MESSAGE(
      "warps of the maps a new game reaches taken only because game code may have written a trigger: ",
      forgetInVanilla.size(), sourcesOf(forgetInVanilla));
  CHECK_MESSAGE(forgetInVanilla.size() == ExpectedForgetDependentInNewGame,
                "forget-dependent warps of the maps a new game reaches: ", forgetInVanilla.size());
}

void checkAmbiguous(const std::vector<WarpList>& ambiguous, const Reach& vanilla) {
  std::string ambiguousList;
  std::size_t ambiguousInVanilla = 0;
  for (const auto& warpsOfSource : ambiguous) {
    ambiguousInVanilla += vanilla.reached.contains(warpsOfSource.front()->map) ? 1 : 0;
    ambiguousList += sourcesOf(warpsOfSource);
  }
  MESSAGE("sources whose warps the policy takes to more than one place: ", ambiguous.size(), " (",
          ambiguousInVanilla, " on the maps a new game reaches)", ambiguousList);
  CHECK_MESSAGE(ambiguous.size() == ExpectedAmbiguousSources,
                "ambiguous sources: ", ambiguous.size());
  CHECK_MESSAGE(ambiguousInVanilla == ExpectedAmbiguousInNewGame,
                "ambiguous sources on the maps a new game reaches: ", ambiguousInVanilla);
}

void checkExceptions(const MapCells& maps, const Reach& open) {
  for (const auto& [map, cellsOfMap] : maps.cells) {
    static_cast<void>(cellsOfMap);
    std::optional<Exception> found;
    if (!open.reached.contains(map)) {
      found = Exception::Unreached;
    } else if (!open.withWayBack.contains(map)) {
      found = Exception::WithoutWayBack;
    }
    const auto expected = std::ranges::find(ExpectedExceptions, map, &MapException::map);
    if (expected == ExpectedExceptions.end()) {
      CHECK_MESSAGE(!found.has_value(),
                    "a map every script warp leaves out, and not in the table: ", map);
      continue;
    }
    INFO(map, ": ", expected->reason);
    CHECK(found == expected->kind);
  }
}

} // namespace

TEST_CASE(
    "the user's disc, extracted: a new game reaches its maps and back, and the scripts join all but a few") {
  const dwe::assets::DiskFileSystem disk;
  const auto vfs = mountContent(disk);
  if (!vfs) {
    MESSAGE("DWE_CONTENT is not set: skipping the reachability of extracted content");
    return;
  }
  const auto table = dwe::assets::loadMapTable(*vfs);
  const auto warps = dwe::game::field::loadFieldWarps(*vfs);
  auto scriptWarps = dwe::game::field::loadScriptWarps(*vfs);
  const auto story = dwe::assets::loadNewGameStory(*vfs);
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  REQUIRE_MESSAGE(warps.has_value(), errorOf(warps));
  REQUIRE_MESSAGE(scriptWarps.has_value(), errorOf(scriptWarps));
  REQUIRE_MESSAGE(story.has_value(), errorOf(story));
  REQUIRE_MESSAGE(
      (!scriptWarps->empty() && story->has_value()),
      "the content has no field/script_warps or data/new_game_story: extract it again with this dwx");
  const TriggerState newGame = newGameTriggers(**story, warps->startMap, warps->startExit);
  checkWarpCounts(*scriptWarps);

  // The cells of each map with data, and the edges of its warp table that a cell fires; the
  // scripts' warps the field runs: on a cell the map has, to a map with data.
  const MapCells maps = mapCells(*vfs, *table);
  const NewGameWarps found = newGameWarps(*scriptWarps, maps, newGame);
  const Reach vanilla = reachFrom(found.newGame, warps->startMap);
  const Reach open = reachFrom(found.any, warps->startMap);
  checkNewGameReach(vanilla, open, maps.cells.size());

  const Exploration explored = exploration(*scriptWarps, maps);
  checkExploration(reachFrom(explored.warps, warps->startMap), open);
  checkStoryWrites(storyWrites(*scriptWarps, maps, explored, newGame, vanilla, warps->startMap),
                   vanilla);

  checkPolicy(found, vanilla);
  // The cells and sections the policy cannot tell apart, every one the scripts have.
  checkAmbiguous(ambiguousSources(*scriptWarps, newGame), vanilla);
  checkExceptions(maps, open);
}

TEST_CASE(
    "the user's disc, extracted: a start after the opening leaves the town's cells to their doors") {
  // The town's cell under the new game's spawn runs the opening while trigger 55 is clear and is
  // the door of room08 after it; the other cell runs the opening only while 75 and 54 are clear
  // (script 164, sections 54 and 66).
  constexpr std::int32_t SpawnCell = 54;
  constexpr std::int32_t OpeningOnlyCell = 66;
  const dwe::assets::DiskFileSystem disk;
  const auto vfs = mountContent(disk);
  if (!vfs) {
    MESSAGE("DWE_CONTENT is not set: skipping the opening of extracted content");
    return;
  }
  const auto warps = dwe::game::field::loadFieldWarps(*vfs);
  const auto scriptWarps = dwe::game::field::loadScriptWarps(*vfs);
  const auto story = dwe::assets::loadNewGameStory(*vfs);
  REQUIRE_MESSAGE(warps.has_value(), errorOf(warps));
  REQUIRE_MESSAGE(scriptWarps.has_value(), errorOf(scriptWarps));
  REQUIRE_MESSAGE(story.has_value(), errorOf(story));
  const std::optional<dwe::assets::NewGameStory> found = story.value_or(std::nullopt);
  if (!found || !found->opening) {
    FAIL("the content has no data/new_game_story with an opening: extract it again with this dwx");
    return;
  }
  const dwe::assets::NewGameStory& newGame = *found;
  const dwe::assets::NewGameOpening& opening = *found->opening;
  CHECK(newGame.map == "twna01");
  CHECK(opening.exit == 9);
  CHECK(opening.section == SpawnCell);
  CHECK(opening.toMap == std::optional<std::string>{"topn01"});
  CHECK(opening.toExit == 9);
  CHECK(opening.sets == std::vector<std::int32_t>{54, 55, 75});
  REQUIRE(warps->startMap == newGame.map);
  REQUIRE(warps->startExit != opening.exit);

  const auto cellGoesTo = [&](const dwe::game::field::TriggerState& state, std::int32_t section) {
    const auto cell =
        dwe::game::field::warpOnCell(*scriptWarps, newGame.map, dwe::game::field::WarpVia::Step,
                                     section, state, dwe::game::field::VanillaUnknownPolicy);
    return cell.warp != nullptr ? cell.warp->targetMap : std::nullopt;
  };
  // Before the opening, as on the spawn, both cells run it.
  const auto ahead = dwe::game::field::newGameTriggers(newGame, newGame.map, opening.exit);
  CHECK(cellGoesTo(ahead, SpawnCell) == opening.toMap);
  CHECK(cellGoesTo(ahead, OpeningOnlyCell) == opening.toMap);
  // From the field's start, which skips it, the spawn's cell is room08's door and the other does
  // nothing.
  const auto skipped =
      dwe::game::field::newGameTriggers(newGame, warps->startMap, warps->startExit);
  CHECK(cellGoesTo(skipped, SpawnCell) == std::optional<std::string>{"room08"});
  CHECK_FALSE(cellGoesTo(skipped, OpeningOnlyCell).has_value());
}
