#pragma once

#include <FieldScriptWarps.hpp>
#include <MapTable.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <vector>

namespace dwe::game::field::testing {

using Graph = std::map<std::string, std::set<std::string>>;
using WarpList = std::vector<const ScriptWarp*>;
using CellKey = std::tuple<std::string, WarpVia, std::int32_t>;

struct Reach {
  std::set<std::string> reached;
  std::set<std::string> withWayBack;
};

struct MapCells {
  std::map<std::string, std::set<std::int32_t>> cells;
  Graph tableWarps;
};

struct NewGameWarps {
  Graph newGame;
  Graph any;
  WarpList withRecursion;
  WarpList allowed;
  WarpList unstructured;
  WarpList forgetDependent;
};

struct Exploration {
  Graph warps;
  std::set<CellKey> cells;
};

struct StoryWrites {
  std::map<std::int32_t, bool> written;
  Reach reach;
};

Reach reachFrom(const Graph& graph, const std::string& start);
bool hasRecursion(const ScriptWarp& warp);
std::string sourcesOf(const WarpList& warps);

MapCells mapCells(const assets::VirtualFileSystem& vfs, const assets::MapTable& table);
NewGameWarps newGameWarps(std::span<const ScriptWarp> warps, const MapCells& maps,
                          const TriggerState& newGame);
std::vector<WarpList> ambiguousSources(std::span<const ScriptWarp> warps,
                                       const TriggerState& newGame);
Exploration exploration(std::span<const ScriptWarp> warps, const MapCells& maps);
StoryWrites storyWrites(std::span<const ScriptWarp> warps, const MapCells& maps,
                        const Exploration& explored, const TriggerState& newGame,
                        const Reach& vanilla, const std::string& startMap);

} // namespace dwe::game::field::testing
