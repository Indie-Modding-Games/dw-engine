#include <AssetId.hpp>
#include <AssetsMapWarps.hpp>
#include <DigimonTable.hpp>
#include <FieldCollisionFixes.hpp>
#include <FieldNpcSpawns.hpp>
#include <FieldRules.hpp>
#include <FieldScriptWarps.hpp>
#include <FileSystem.hpp>
#include <MapTable.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "map_reach.hpp"

namespace dwe::dwx {

namespace {

// What the audit of a pack stack reads besides the maps' own documents.
struct StackFacts {
  assets::MapTable maps;
  std::vector<game::field::CollisionFix> fixes;
  std::vector<game::field::ScriptWarp> scriptWarps;
  std::vector<game::field::NpcSpawnRule> spawns;
  std::optional<assets::DigimonTable> species;
  float radius = 100.0F;
};

using ExitsOf = std::map<std::string, std::set<std::int32_t>, std::less<>>;
using Documents = std::map<std::string, assets::MapDocument, std::less<>>;

// The optional facts: script warps, NPC spawns, the player's radius and the species' radii.
void readOptionalFacts(const assets::VirtualFileSystem& vfs, StackFacts& facts) {
  if (auto warps = game::field::loadScriptWarps(vfs)) {
    facts.scriptWarps = std::move(*warps);
  }
  if (auto spawns = game::field::loadNpcSpawns(vfs)) {
    facts.spawns = std::move(*spawns);
  }
  if (auto rules = game::field::loadFieldRules(vfs)) {
    facts.radius = rules->player.radius;
  }
  const auto id = assets::AssetId::parse("data/digimon");
  if (!id || vfs.resolve(*id) == nullptr) {
    return;
  }
  if (auto species = assets::loadDigimonTable(vfs, *id)) {
    facts.species = std::move(*species);
  }
}

core::Result<StackFacts> readStackFacts(const assets::VirtualFileSystem& vfs) {
  StackFacts facts;
  auto table = assets::loadMapTable(vfs);
  if (!table) {
    return std::unexpected{table.error()};
  }
  facts.maps = std::move(*table);
  auto fixes = game::field::loadCollisionFixes(vfs);
  if (!fixes) {
    return std::unexpected{fixes.error()};
  }
  facts.fixes = std::move(*fixes);
  readOptionalFacts(vfs, facts);
  return facts;
}

// Every map of the table whose data the stack has, with its warps resolved and its collision
// fixed as the game fixes it.
Documents loadDocuments(const assets::VirtualFileSystem& vfs, const StackFacts& facts) {
  Documents documents;
  for (const assets::MapEntry& entry : facts.maps.maps) {
    auto dataId = assets::mapDataId(entry.id);
    if (!dataId || vfs.resolve(*dataId) == nullptr) {
      continue;
    }
    auto document = assets::loadMapDocument(vfs, entry.id);
    if (!document) {
      continue; // checkContent reports it
    }
    (void)assets::resolveWarpTargets(*document, facts.maps, assets::isBaseMapData(vfs, entry.id));
    game::field::applyCollisionFixes(document->collision, entry.id, facts.fixes);
    documents.emplace(entry.id, std::move(*document));
  }
  return documents;
}

// The exits each map is arrived at by: map warps, script warps and the start of a new game.
ExitsOf arrivalsOf(const assets::VirtualFileSystem& vfs, const Documents& documents,
                   const StackFacts& facts) {
  ExitsOf arrivals;
  for (const auto& [id, document] : documents) {
    for (const assets::MapWarp& warp : document.warps) {
      if (warp.targetMapId) {
        arrivals[*warp.targetMapId].insert(warp.targetExit);
      }
    }
  }
  for (const game::field::ScriptWarp& warp : facts.scriptWarps) {
    if (warp.targetMap && !warp.arrivalSection) {
      arrivals[*warp.targetMap].insert(warp.targetExit);
    }
  }
  if (auto start = game::field::loadFieldWarps(vfs)) {
    arrivals[start->startMap].insert(start->startExit);
  }
  return arrivals;
}

void addWarps(ReachMap& map, const assets::MapDocument& document, const ExitsOf& arrivals) {
  const auto entered = arrivals.find(map.id);
  for (const assets::MapWarp& warp : document.warps) {
    if (entered != arrivals.end() && entered->second.contains(warp.exit)) {
      map.arrivals.push_back({.exit = warp.exit, .position = assets::warpSpawn(warp).position});
    }
    if (warp.spawn.x != 0 || warp.spawn.z != 0) {
      map.fallbackStarts.push_back(assets::warpSpawn(warp).position);
    }
    if (warp.targetMapId) {
      map.exits.push_back(warp.exit);
    }
  }
}

void addScriptExits(ReachMap& map, const StackFacts& facts) {
  for (const game::field::ScriptWarp& warp : facts.scriptWarps) {
    if (warp.map == map.id && warp.via == game::field::WarpVia::Step && warp.targetMap &&
        warp.section > 0 && warp.section < 256 &&
        !std::ranges::contains(map.scriptExits, static_cast<std::uint8_t>(warp.section))) {
      map.scriptExits.push_back(static_cast<std::uint8_t>(warp.section));
    }
  }
}

// The NPCs that talk on touch stand in the player's way.
void addTouchingNpcs(ReachMap& map, const assets::MapDocument& document, const StackFacts& facts) {
  for (std::size_t slot = 0; slot < document.npcs.size(); ++slot) {
    const assets::MapNpc& record = document.npcs[slot];
    const bool touched = std::ranges::any_of(facts.spawns, [&](const auto& rule) {
      return rule.map == map.id && rule.slot == slot && rule.autotalk;
    });
    if (!touched || record.currentHp == 0 || !record.digimon || !facts.species) {
      continue;
    }
    if (const assets::DigimonRow* row = facts.species->find(*record.digimon)) {
      map.npcs.push_back({.slot = slot,
                          .position = assets::toWorldPosition(record.position),
                          .radius = static_cast<float>(row->radius)});
    }
  }
}

std::vector<ReachMap> reachMapsOf(Documents& documents, const ExitsOf& arrivals,
                                  const StackFacts& facts) {
  std::vector<ReachMap> maps;
  for (auto& [id, document] : documents) {
    ReachMap& map = maps.emplace_back();
    map.id = id;
    map.collision = std::move(document.collision);
    addWarps(map, document, arrivals);
    addScriptExits(map, facts);
    addTouchingNpcs(map, document, facts);
  }
  return maps;
}

// Audits every map, on several threads.
std::vector<std::vector<ReachFinding>> auditAll(std::span<const ReachMap> maps, float radius) {
  std::vector<std::vector<ReachFinding>> findings(maps.size());
  std::atomic<std::size_t> next{0};
  const auto worker = [&] {
    for (std::size_t index = next++; index < maps.size(); index = next++) {
      findings[index] = auditReach(maps[index], radius);
    }
  };
  std::vector<std::jthread> threads(std::clamp(std::thread::hardware_concurrency(), 1U, 16U) - 1);
  for (std::jthread& thread : threads) {
    thread = std::jthread{worker};
  }
  worker();
  for (std::jthread& thread : threads) {
    thread.join();
  }
  return findings;
}

} // namespace

core::Result<std::vector<MapReach>> auditStackReach(const assets::VirtualFileSystem& vfs) {
  auto fixesId = assets::AssetId::parse("field/collision_fixes");
  if (!fixesId || vfs.resolve(*fixesId) == nullptr) {
    return std::vector<MapReach>{};
  }
  const auto facts = readStackFacts(vfs);
  if (!facts) {
    return std::unexpected{facts.error()};
  }
  Documents documents = loadDocuments(vfs, *facts);
  const ExitsOf arrivals = arrivalsOf(vfs, documents, *facts);
  const std::vector<ReachMap> maps = reachMapsOf(documents, arrivals, *facts);
  std::vector<std::vector<ReachFinding>> findings = auditAll(maps, facts->radius);
  std::vector<MapReach> out;
  for (std::size_t index = 0; index < maps.size(); ++index) {
    const std::string& id = maps[index].id;
    std::erase_if(findings[index],
                  [&](const ReachFinding& finding) { return allowedReach(id, finding); });
    if (findings[index].empty()) {
      continue;
    }
    auto dataId = assets::mapDataId(id);
    const assets::AssetSource* source = dataId ? vfs.resolve(*dataId) : nullptr;
    out.push_back({.map = id,
                   .file = source != nullptr ? assets::pathText(source->file) : id,
                   .findings = std::move(findings[index])});
  }
  return out;
}

} // namespace dwe::dwx
