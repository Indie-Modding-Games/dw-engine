#include "ReachabilitySurvey.hpp"

#include <CoreCollisionTriggers.hpp>
#include <CoreMessage.hpp>
#include <MapDocument.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <variant>

#include "messages.hpp"

namespace dwe::game::field::testing {

namespace {

std::set<std::string> reach(const Graph& graph, const std::string& from) {
  std::set<std::string> seen{from};
  std::vector<std::string> pending{from};
  while (!pending.empty()) {
    const std::string map = pending.back();
    pending.pop_back();
    const auto next = graph.find(map);
    if (next == graph.end()) {
      continue;
    }
    for (const std::string& target : next->second) {
      if (seen.insert(target).second) {
        pending.push_back(target);
      }
    }
  }
  return seen;
}

Graph reversed(const Graph& graph) {
  Graph back;
  for (const auto& [from, targets] : graph) {
    for (const std::string& target : targets) {
      back[target].insert(from);
    }
  }
  return back;
}

bool hasRecursion(const WarpGuard& guard) {
  return std::ranges::any_of(
      guard.terms, [](const auto& term) { return std::holds_alternative<GuardRecursion>(term); });
}

bool runsOnCell(const ScriptWarp& warp, const MapCells& maps) {
  const bool runs = warp.via == WarpVia::Step || warp.via == WarpVia::Confirm;
  const auto map = maps.cells.find(warp.map);
  return runs && map != maps.cells.end() && map->second.contains(warp.section);
}

bool hasData(const MapCells& maps, const std::optional<std::string>& map) {
  return map && maps.cells.contains(*map);
}

void addCellWarp(NewGameWarps& found, std::span<const ScriptWarp> warps, const ScriptWarp& warp,
                 const MapCells& maps, const TriggerState& newGame) {
  const auto cell =
      warpOnCell(warps, warp.map, warp.via, warp.section, newGame, VanillaUnknownPolicy);
  if (cell.warp == nullptr || !hasData(maps, cell.warp->targetMap)) {
    return;
  }
  found.newGame[warp.map].insert(*cell.warp->targetMap);
  if (!cell.decision.allowed.empty()) {
    found.allowed.push_back(cell.warp);
  }
  const std::string gameCode = core::formatMessage(messages::GameCodeSite, "");
  if (std::ranges::any_of(cell.decision.allowed,
                          [&](const std::string& reason) { return reason.contains(gameCode); })) {
    found.forgetDependent.push_back(cell.warp);
  }
}

} // namespace

Reach reachFrom(const Graph& graph, const std::string& start) {
  Reach result{.reached = reach(graph, start), .withWayBack = {}};
  const std::set<std::string> back = reach(reversed(graph), start);
  std::ranges::set_intersection(result.reached, back,
                                std::inserter(result.withWayBack, result.withWayBack.begin()));
  return result;
}

bool hasRecursion(const ScriptWarp& warp) {
  return hasRecursion(warp.scriptGuard) || hasRecursion(warp.guard);
}

std::string sourcesOf(const WarpList& warps) {
  std::string text;
  for (const auto* warp : warps) {
    text += std::format("\n  {} cell {} -> {}: {}", warp->map, warp->section,
                        warp->targetMap.value_or("?"), warp->source);
  }
  return text;
}

MapCells mapCells(const assets::VirtualFileSystem& vfs, const assets::MapTable& table) {
  MapCells maps;
  for (const assets::MapEntry& entry : table.maps) {
    const auto map = assets::loadMapDocument(vfs, entry.id);
    if (!map) {
      continue;
    }
    std::set<std::int32_t>& values = maps.cells[entry.id];
    for (std::int32_t row = 0; row < assets::MapCollision::Size; ++row) {
      for (std::int32_t column = 0; column < assets::MapCollision::Size; ++column) {
        values.insert(map->collision.trigger({.column = column, .row = row}).value_or(0));
      }
    }
    for (const assets::MapWarp& warp : map->warps) {
      if (warp.targetMapId && values.contains(core::collision::FirstWarpTrigger + warp.exit)) {
        maps.tableWarps[entry.id].insert(*warp.targetMapId);
      }
    }
  }
  return maps;
}

NewGameWarps newGameWarps(std::span<const ScriptWarp> warps, const MapCells& maps,
                          const TriggerState& newGame) {
  NewGameWarps found;
  found.newGame = maps.tableWarps;
  found.any = maps.tableWarps;
  std::set<CellKey> cellsDecided;
  for (const ScriptWarp& warp : warps) {
    if (hasRecursion(warp)) {
      found.withRecursion.push_back(&warp);
    }
    if (!runsOnCell(warp, maps) || !hasData(maps, warp.targetMap)) {
      continue;
    }
    found.any[warp.map].insert(*warp.targetMap);
    const auto decision = decide(warp, newGame, VanillaUnknownPolicy);
    if (decision.truth == Truth::Unknown &&
        (warp.guard.unstructured || warp.scriptGuard.unstructured)) {
      found.unstructured.push_back(&warp);
    }
    // A new game takes on each cell only the first warp that is taken, as the field does.
    if (cellsDecided.insert(CellKey{warp.map, warp.via, warp.section}).second) {
      addCellWarp(found, warps, warp, maps, newGame);
    }
  }
  return found;
}

std::vector<WarpList> ambiguousSources(std::span<const ScriptWarp> warps,
                                       const TriggerState& newGame) {
  std::set<CellKey> sources;
  std::vector<WarpList> ambiguous;
  for (const ScriptWarp& warp : warps) {
    if (!sources.insert(CellKey{warp.map, warp.via, warp.section}).second) {
      continue;
    }
    auto cell = warpOnCell(warps, warp.map, warp.via, warp.section, newGame, VanillaUnknownPolicy);
    if (!cell.ambiguous.empty()) {
      ambiguous.push_back(std::move(cell.ambiguous));
    }
  }
  return ambiguous;
}

Exploration exploration(std::span<const ScriptWarp> warps, const MapCells& maps) {
  Exploration explored{.warps = maps.tableWarps, .cells = {}};
  const MapFilter hasMap = [&](std::string_view map) {
    return maps.cells.contains(std::string{map});
  };
  for (const ScriptWarp& warp : warps) {
    if (!runsOnCell(warp, maps) ||
        !explored.cells.insert(CellKey{warp.map, warp.via, warp.section}).second) {
      continue;
    }
    for (const ScriptWarp* place :
         explorationWarps(warps, warp.map, warp.via, warp.section, hasMap)) {
      explored.warps[warp.map].insert(*place->targetMap);
    }
  }
  return explored;
}

StoryWrites storyWrites(std::span<const ScriptWarp> warps, const MapCells& maps,
                        const Exploration& explored, const TriggerState& newGame,
                        const Reach& vanilla, const std::string& startMap) {
  StoryWrites writes{.written = {}, .reach = vanilla};
  for (bool changed = true; changed;) {
    changed = false;
    const TriggerState state = [&](std::int32_t trigger) -> std::optional<bool> {
      const auto found = writes.written.find(trigger);
      return found != writes.written.end() ? std::optional{found->second} : newGame(trigger);
    };
    Graph storyGraph = maps.tableWarps;
    for (const auto& [map, via, section] : explored.cells) {
      const auto cell = writes.reach.reached.contains(map)
                            ? warpOnCell(warps, map, via, section, state, VanillaUnknownPolicy)
                            : CellWarp{};
      if (cell.warp == nullptr || !hasData(maps, cell.warp->targetMap)) {
        continue;
      }
      storyGraph[map].insert(*cell.warp->targetMap);
      for (const FlagEffect& effect : cell.warp->setsFlags) {
        const auto [entry, added] = writes.written.try_emplace(effect.trigger, effect.set);
        changed = changed || added;
        CHECK_MESSAGE(entry->second == effect.set, "trigger ", effect.trigger,
                      " both set and cleared");
      }
    }
    writes.reach = reachFrom(storyGraph, startMap);
  }
  return writes;
}

} // namespace dwe::game::field::testing
