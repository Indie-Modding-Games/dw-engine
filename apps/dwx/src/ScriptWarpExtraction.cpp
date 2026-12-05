#include "ScriptWarpExtraction.hpp"

#include <CoreYaml.hpp>
#include <MapFile.hpp>
#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptWarps.hpp>
#include <ScriptYaml.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "asset_names.hpp"
#include "map_extractors.hpp"

namespace dwe::dwx {

namespace {

// field/script_warps: the map changes of the event scripts; data/new_game_story: the triggers a new
// game sets.
constexpr std::string_view ScriptWarpsDocument = "script_warps";
constexpr std::string_view NewGameStoryDocument = "new_game_story";
// field/npc_spawns: the NPCs each map's MAPHEAD section puts on it, with their guards.
constexpr std::string_view NpcSpawnsDocument = "npc_spawns";

// A script listed and structured, for the walks of formats::script.
struct WalkedScript {
  formats::script::ScriptListing listing;
  formats::script::StructuredScript structured;
};

// The opening of a new game (formats::script::findNewGameOpening): the map change the cell under
// the first map's spawn makes. Noted when the map cannot be read or its cell makes none.
void addNewGameOpening(Extraction& extraction, const Disc& disc,
                       formats::script::NewGameTriggers& newGame,
                       const formats::script::ScriptLookup& lookup,
                       const formats::script::MapName& mapName) {
  const std::string map = mapName(newGame.map).value_or(std::to_string(newGame.map));
  const auto file = readMapOf(disc, newGame.map);
  if (!file) {
    extraction.notes.push_back(
        std::format("the first map {} cannot be read ({}), so data/{} has no opening", map,
                    file.error().message, NewGameStoryDocument));
    return;
  }
  const auto cell = formats::map::collisionUnderSpawn(*file, formats::script::NewGameExit);
  if (!cell) {
    extraction.notes.push_back(
        std::format("a new game's spawn on {} at exit {} is on no cell, so data/{} has no "
                    "opening",
                    map, formats::script::NewGameExit, NewGameStoryDocument));
    return;
  }
  auto found = formats::script::findNewGameOpening(newGame, *cell, lookup);
  if (!found) {
    extraction.notes.push_back(std::format(
        "a new game's spawn on {} at exit {} makes no certain map change ({}), "
        "so data/{} has no opening",
        map, formats::script::NewGameExit, found.error().message, NewGameStoryDocument));
    return;
  }
  newGame.opening = std::move(*found);
  const formats::script::NewGameOpening& opening = *newGame.opening;
  extraction.notes.push_back(
      std::format("a new game's spawn on {} at exit {} is on step cell {}, which goes to {} "
                  "exit {} at once and sets {} triggers: data/{} keeps it as the opening",
                  map, opening.exit, opening.section,
                  mapName(opening.screen).value_or(std::to_string(opening.screen)),
                  opening.screenExit, opening.sets.size(), NewGameStoryDocument));
}

// Every script of the pack listed and structured; one that does not structure is noted.
std::map<std::uint16_t, WalkedScript>
walkScripts(Extraction& extraction,
            const std::map<std::uint16_t, std::span<const std::byte>>& scripts) {
  std::map<std::uint16_t, WalkedScript> walked;
  for (const auto& [id, bytes] : scripts) {
    const auto disassembly = formats::script::disassembleScript(bytes);
    if (!disassembly) {
      continue;
    }
    auto listing = formats::script::listingOf(*disassembly);
    auto structured = formats::script::structureScript(listing);
    if (!structured) {
      extraction.notes.push_back(
          std::format("script {} does not structure ({}); its map changes are left out", id,
                      structured.error().message));
      continue;
    }
    walked.emplace(
        id, WalkedScript{.listing = std::move(listing), .structured = std::move(*structured)});
  }
  return walked;
}

// The sections NPCs run, by map: the script ids of each map's NPCs (overworld.c: loadMapDigimon).
// A map whose file cannot be read has none.
std::set<std::pair<std::uint16_t, std::uint16_t>> npcTalks(Extraction& extraction, const Disc& disc,
                                                           const GameTables& tables) {
  std::set<std::pair<std::uint16_t, std::uint16_t>> talks;
  std::size_t unreadMaps = 0;
  for (std::size_t map = 0; map < tables.tables.mapEntries.size(); ++map) {
    if (tables.tables.mapEntries[map].filename.empty()) {
      continue;
    }
    const auto file = readMapOf(disc, map);
    if (!file) {
      ++unreadMaps;
      continue;
    }
    for (const formats::map::MapNpc& npc : file->entities.npcs) {
      if (npc.scriptId >= 0) {
        talks.emplace(static_cast<std::uint16_t>(map), static_cast<std::uint16_t>(npc.scriptId));
      }
    }
  }
  if (unreadMaps != 0) {
    extraction.notes.push_back(
        std::format("{} maps cannot be read, so their NPCs' sections are not told apart "
                    "from other sections in field/{}",
                    unreadMaps, ScriptWarpsDocument));
  }
  return talks;
}

// What the map changes are: how each starts, and how many have no condition, teleport, lead
// nowhere known or are transport picks.
void noteWarps(Extraction& extraction, const formats::script::ScriptWarps& warps,
               const formats::script::MapName& mapName, std::size_t transportEntries) {
  std::array<std::size_t, 5> byVia{};
  std::size_t transportPicks = 0;
  std::size_t unguarded = 0;
  std::size_t teleports = 0;
  std::size_t unnamed = 0;
  for (const formats::script::ScriptWarp& warp : warps.warps) {
    ++byVia.at(static_cast<std::size_t>(warp.via));
    unguarded += warp.scriptGuard.terms.empty() && !warp.scriptGuard.unstructured &&
                         warp.change.path.guard.terms.empty() &&
                         !warp.change.path.guard.unstructured
                     ? 1
                     : 0;
    teleports += warp.change.screenVariable ? 1 : 0;
    transportPicks += warp.transport ? 1 : 0;
    unnamed +=
        warp.change.screen && !mapName(static_cast<std::uint16_t>(*warp.change.screen)) ? 1 : 0;
  }
  extraction.notes.push_back(
      std::format("{} map changes in the maps' scripts: {} on stepping on a cell, {} on "
                  "confirm, {} on entering, {} on talking to an NPC, {} from other sections; {} "
                  "without a condition, {} teleports (the map is in a variable), {} to a "
                  "screen no map has; {} are picks of the transport menu ({} entries)",
                  warps.warps.size(), byVia[0], byVia[1], byVia[2], byVia[4], byVia[3], unguarded,
                  teleports, unnamed, transportPicks, transportEntries));
}

// field/npc_spawns: the NPCs each map's MAPHEAD section puts on it.
core::Result<void> addNpcSpawns(Extraction& extraction, const formats::script::ScriptWarps& warps,
                                const formats::script::ScriptLookup& lookup,
                                const formats::script::MapName& mapName) {
  const auto spawns = formats::script::findMapHeadSpawns(lookup);
  auto spawnsOutput = yamlOutput(names::fieldDocument(NpcSpawnsDocument),
                                 formats::script::mapHeadSpawnsToYaml(spawns, lookup, mapName));
  if (!spawnsOutput) {
    return std::unexpected{spawnsOutput.error()};
  }
  extraction.outputs.push_back(std::move(*spawnsOutput));
  const auto guarded =
      std::ranges::count_if(spawns, [](const formats::script::MapHeadSpawn& spawn) {
        return !spawn.guard.terms.empty() || spawn.guard.unstructured;
      });
  extraction.notes.push_back(std::format("{} NPC spawns in the maps' MAPHEAD sections, {} guarded",
                                         spawns.size(), guarded));
  extraction.notes.push_back(
      std::format("{} MAPHEAD sections load no map's script (new game, death, transport...); "
                  "their map changes are not in field/{}",
                  warps.otherMapHeadSections.size(), ScriptWarpsDocument));
  return {};
}

// data/new_game_story: the triggers a new game sets, and its opening.
core::Result<void> addNewGameStory(Extraction& extraction, const Disc& disc,
                                   const formats::script::ScriptLookup& lookup,
                                   const formats::script::MapName& mapName) {
  auto newGame = formats::script::findNewGameTriggers(lookup);
  if (!newGame) {
    extraction.notes.push_back(std::format(
        "MAPHEAD has no new-game section; data/{} is not written", NewGameStoryDocument));
    return {};
  }
  if (!newGame->agreed) {
    extraction.notes.push_back(
        std::format("the paths of a new game end with different triggers set; data/{} "
                    "keeps the ones they share",
                    NewGameStoryDocument));
  }
  addNewGameOpening(extraction, disc, *newGame, lookup, mapName);
  auto story = yamlOutput(names::tableDocument(NewGameStoryDocument),
                          formats::script::newGameTriggersToYaml(*newGame, mapName));
  if (!story) {
    return std::unexpected{story.error()};
  }
  extraction.outputs.push_back(std::move(*story));
  return {};
}

} // namespace

core::Result<OutputFile> yamlOutput(const core::Result<assets::AssetId>& id,
                                    const core::YamlNode& node) {
  if (!id) {
    return std::unexpected{id.error()};
  }
  const auto text = core::emitYaml(node);
  if (!text) {
    return std::unexpected{text.error()};
  }
  const auto bytes = std::as_bytes(std::span{*text});
  return OutputFile{
      .id = *id, .extension = "yaml", .bytes = std::vector<std::byte>(bytes.begin(), bytes.end())};
}

core::Result<void>
addScriptWarps(Extraction& extraction, const Disc& disc,
               const std::map<std::uint16_t, std::span<const std::byte>>& scripts) {
  const std::map<std::uint16_t, WalkedScript> walked = walkScripts(extraction, scripts);
  const GameTables* tables = disc.tables();
  if (tables == nullptr) {
    extraction.notes.push_back(
        std::format("the executable's tables are unknown, so field/{} and data/{} are not "
                    "written",
                    ScriptWarpsDocument, NewGameStoryDocument));
    return {};
  }
  const formats::script::ScriptLookup lookup =
      [&walked](std::uint16_t id) -> std::optional<formats::script::WalkableScript> {
    const auto found = walked.find(id);
    if (found == walked.end()) {
      return std::nullopt;
    }
    return formats::script::WalkableScript{.listing = &found->second.listing,
                                           .structured = &found->second.structured};
  };
  const formats::script::MapName mapName =
      [tables](std::uint16_t map) -> std::optional<std::string> {
    if (map >= tables->ids.maps.size() || tables->ids.maps[map].empty()) {
      return std::nullopt;
    }
    return tables->ids.maps[map];
  };
  const std::set<std::pair<std::uint16_t, std::uint16_t>> talks =
      npcTalks(extraction, disc, *tables);
  formats::script::ScriptWarpSources sources{
      .talks = [&talks](std::uint16_t map,
                        std::uint16_t section) { return talks.contains({map, section}); },
      .transport = {}};
  for (const formats::exe::TransportTarget& target : tables->tables.transportTargets) {
    sources.transport.push_back(
        {.map = target.mapId, .exit = target.exit, .trigger = target.trigger, .cost = target.cost});
  }
  const auto warps = formats::script::findScriptWarps(lookup, sources);
  auto output = yamlOutput(names::fieldDocument(ScriptWarpsDocument),
                           formats::script::scriptWarpsToYaml(warps, lookup, mapName));
  if (!output) {
    return std::unexpected{output.error()};
  }
  extraction.outputs.push_back(std::move(*output));
  noteWarps(extraction, warps, mapName, sources.transport.size());
  if (auto spawns = addNpcSpawns(extraction, warps, lookup, mapName); !spawns) {
    return spawns;
  }
  return addNewGameStory(extraction, disc, lookup, mapName);
}

} // namespace dwe::dwx
