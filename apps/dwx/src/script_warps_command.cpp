#include "script_warps_command.hpp"

#include <AssetId.hpp>
#include <CoreMessage.hpp>
#include <CoreNumberText.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <MountedPacks.hpp>
#include <ScriptGuardedWalk.hpp>
#include <ScriptLuaReader.hpp>
#include <ScriptWarps.hpp>

#include <algorithm>
#include <cstdint>
#include <format>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <print>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "PackStoryModules.hpp"
#include "dwx.hpp"
#include "messages.hpp"

namespace dwe::dwx {

namespace {

namespace script = formats::script;

constexpr std::string_view ScriptWarpsId = "field/script_warps";
constexpr std::string_view NpcSpawnsId = "field/npc_spawns";
constexpr std::string_view TransportSection = "bird_transport";
constexpr std::string_view DestinationsKey = "destinations";

// An integer field of a destination, within [0, most].
std::optional<std::uint32_t> field(const core::YamlNode& node, std::string_view key,
                                   std::uint32_t most) {
  const core::YamlNode* value = node.find(key);
  if (value == nullptr || !value->isScalar()) {
    return std::nullopt;
  }
  const std::optional<std::uint32_t> number = core::wholeNumber<std::uint32_t>(value->text());
  return number > most ? std::nullopt : number;
}

// The number of a destination's map: a number, or the id of a pack's map ("my_mod:cave").
core::Result<std::optional<std::uint32_t>>
mapField(const core::YamlNode& node, const assets::MapTable& table, std::string_view file) {
  const core::YamlNode* value = node.find("map");
  if (value == nullptr || !value->isScalar() || !value->text().contains(':')) {
    return field(node, "map", std::numeric_limits<std::uint16_t>::max());
  }
  const assets::MapEntry* entry = table.find(value->text());
  if (entry == nullptr) {
    return core::fail(core::formatMessage(messages::ScriptWarpsUnknownMap, file, value->text()));
  }
  return std::optional{static_cast<std::uint32_t>(entry->index)};
}

// The transport menu's destinations of rules/<rules>/bird_transport (packages/session:
// BirdTransportRules reads the same list): the map, the entry it arrives at, the trigger that lists
// it and its cost. A ruleset without the file has none, and a note says so.
core::Result<std::vector<script::TransportDestination>>
readTransport(const assets::VirtualFileSystem& files, std::string_view rules,
              const assets::MapTable& table, std::vector<std::string>& notes) {
  const std::string id = std::format("rules/{}/{}", rules, TransportSection);
  auto asset = assets::AssetId::parse(id);
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  if (files.resolve(*asset) == nullptr) {
    notes.push_back(core::formatMessage(messages::ScriptWarpsNoTransport, id));
    return std::vector<script::TransportDestination>{};
  }
  auto text = readPackText(files, id);
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto document = core::parseYaml(*text);
  if (!document) {
    return core::fail(std::format("{}: {}", id, document.error().message));
  }
  const core::YamlNode* destinations =
      document->isMapping() ? document->find(DestinationsKey) : nullptr;
  if (destinations == nullptr || !destinations->isSequence()) {
    return core::fail(core::formatMessage(messages::ScriptWarpsBadTransport, id, DestinationsKey));
  }
  std::vector<script::TransportDestination> transport;
  for (const core::YamlNode& place : destinations->items()) {
    auto read = mapField(place, table, id);
    if (!read) {
      return std::unexpected{read.error()};
    }
    const std::optional<std::uint32_t> map = *read;
    const auto entry = field(place, "entry", std::numeric_limits<std::uint8_t>::max());
    const auto trigger = field(place, "trigger", std::numeric_limits<std::uint16_t>::max());
    const auto cost = field(place, "cost", std::numeric_limits<std::uint32_t>::max());
    if (!place.isMapping() || !map || !entry || !trigger || !cost) {
      return core::fail(
          core::formatMessage(messages::ScriptWarpsBadTransport, id, DestinationsKey));
    }
    transport.push_back({.map = static_cast<std::uint16_t>(*map),
                         .exit = static_cast<std::uint8_t>(*entry),
                         .trigger = static_cast<std::uint16_t>(*trigger),
                         .cost = *cost});
  }
  return transport;
}

// The maps' ids by number, empty where the table numbers none.
std::vector<std::string> mapIds(const assets::MapTable& table) {
  std::vector<std::string> ids;
  for (const assets::MapEntry& entry : table.maps) {
    if (entry.index < 0) {
      continue;
    }
    const auto at = static_cast<std::size_t>(entry.index);
    ids.resize(std::max(ids.size(), at + 1));
    ids[at] = entry.id;
  }
  return ids;
}

// Writes a derived document, making its folder (a mod's field/) when there is none; false, having
// said why, when it cannot.
bool writeDerivedText(const std::filesystem::path& path, std::string_view text) {
  if (path.has_parent_path()) {
    std::error_code ignored;
    std::filesystem::create_directories(path.parent_path(), ignored);
  }
  std::ofstream file{path, std::ios::binary};
  file << text;
  file.close();
  if (!file) {
    std::println(stderr, "dwx: {}",
                 core::formatMessage(messages::ScriptWarpsCannotWrite, assets::pathText(path)));
    return false;
  }
  return true;
}

// Where two documents first differ: the line number and both lines.
std::string firstDifference(std::string_view packed, std::string_view derived) {
  std::size_t line = 1;
  while (true) {
    const std::size_t packedEnd = packed.find('\n');
    const std::size_t derivedEnd = derived.find('\n');
    const std::string_view packedLine = packed.substr(0, packedEnd);
    const std::string_view derivedLine = derived.substr(0, derivedEnd);
    if (packedLine != derivedLine ||
        (packedEnd == std::string_view::npos) != (derivedEnd == std::string_view::npos)) {
      return core::formatMessage(messages::ScriptWarpsDifferAt, line, packedLine, derivedLine);
    }
    if (packedEnd == std::string_view::npos) {
      return {};
    }
    packed.remove_prefix(packedEnd + 1);
    derived.remove_prefix(derivedEnd + 1);
    ++line;
  }
}

// The packs of some folders, mounted in that order, read through the disk, which lives as long as
// the program.
core::Result<assets::MountedPacks> mountFolders(std::span<const std::filesystem::path> folders) {
  static const assets::DiskFileSystem disk;
  return assets::mountPackFolders(disk, folders);
}

} // namespace

core::Result<DerivedScriptWarps> deriveScriptWarps(const assets::VirtualFileSystem& files,
                                                   std::string_view rules) {
  DerivedScriptWarps derived;
  auto table = assets::loadMapTable(files);
  if (!table) {
    return std::unexpected{table.error()};
  }
  auto modules = readStoryModules(files, derived.notes, mapIds(*table));
  if (!modules) {
    return std::unexpected{modules.error()};
  }
  derived.modules = modules->size();
  auto transport = readTransport(files, rules, *table, derived.notes);
  if (!transport) {
    return std::unexpected{transport.error()};
  }
  // The sections NPCs run, by map: the script ids of each map's NPCs, as dwx extract reads them
  // from the map files. A map whose document does not read has none.
  std::set<std::pair<std::uint16_t, std::uint16_t>> talks;
  std::string unreadMaps;
  for (const assets::MapEntry& entry : table->maps) {
    if (!entry.hasFile()) {
      continue;
    }
    const auto document = assets::loadMapDocument(files, entry.id);
    if (!document) {
      unreadMaps += std::format("\n  {}: {}", entry.id, document.error().message);
      continue;
    }
    for (const assets::MapNpc& npc : document->npcs) {
      if (npc.scriptId >= 0) {
        talks.emplace(static_cast<std::uint16_t>(entry.index),
                      static_cast<std::uint16_t>(npc.scriptId));
      }
    }
  }
  if (!unreadMaps.empty()) {
    derived.notes.push_back(core::formatMessage(messages::ScriptWarpsUnreadMaps, unreadMaps));
  }
  const script::ScriptLookup lookup =
      [&modules](std::uint16_t id) -> std::optional<script::WalkableScript> {
    const auto found = modules->find(id);
    if (found == modules->end()) {
      return std::nullopt;
    }
    return script::WalkableScript{.listing = &found->second.listing,
                                  .structured = &found->second.structured,
                                  .offsets = found->second.offsets};
  };
  const script::MapName mapName = [&table](std::uint16_t map) -> std::optional<std::string> {
    const assets::MapEntry* entry = table->findByIndex(map);
    if (entry == nullptr) {
      return std::nullopt;
    }
    return entry->id;
  };
  const script::ScriptWarpSources sources{
      .talks = [&talks](std::uint16_t map,
                        std::uint16_t section) { return talks.contains({map, section}); },
      .transport = std::move(*transport)};
  const script::ScriptWarps warps = script::findScriptWarps(lookup, sources);
  derived.warps = warps.warps.size();
  auto text = core::emitYaml(script::scriptWarpsToYaml(warps, lookup, mapName));
  if (!text) {
    return std::unexpected{text.error()};
  }
  derived.yaml = std::move(*text);
  const std::vector<script::MapHeadSpawn> spawns = script::findMapHeadSpawns(lookup);
  derived.spawns = spawns.size();
  auto spawnsText = core::emitYaml(script::mapHeadSpawnsToYaml(spawns, lookup, mapName));
  if (!spawnsText) {
    return std::unexpected{spawnsText.error()};
  }
  derived.spawnsYaml = std::move(*spawnsText);
  return derived;
}

core::Result<DerivedScriptWarps> deriveScriptWarps(std::span<const std::filesystem::path> folders,
                                                   std::string_view rules) {
  auto mounted = mountFolders(folders);
  if (!mounted) {
    return std::unexpected{mounted.error()};
  }
  return deriveScriptWarps(mounted->files, rules);
}

int scriptWarpsCommand(std::span<const std::filesystem::path> folders,
                       const ScriptWarpsOutputs& outputs, std::string_view rules) {
  auto mounted = mountFolders(folders);
  auto derived = mounted ? deriveScriptWarps(mounted->files, rules)
                         : core::Result<DerivedScriptWarps>{std::unexpected{mounted.error()}};
  if (!derived) {
    std::println(stderr, "dwx: {}", derived.error().message);
    return ExitFailed;
  }
  for (const std::string& note : derived->notes) {
    std::println(stderr, "note: {}", note);
  }
  if (outputs.warps || outputs.spawns) {
    if (outputs.warps) {
      if (!writeDerivedText(*outputs.warps, derived->yaml)) {
        return ExitFailed;
      }
      std::println("{}", core::formatMessage(messages::ScriptWarpsWritten,
                                             assets::pathText(*outputs.warps), derived->warps,
                                             derived->modules));
    }
    if (outputs.spawns) {
      if (!writeDerivedText(*outputs.spawns, derived->spawnsYaml)) {
        return ExitFailed;
      }
      std::println("{}", core::formatMessage(messages::NpcSpawnsWritten,
                                             assets::pathText(*outputs.spawns), derived->spawns,
                                             derived->modules));
    }
    return ExitOk;
  }
  auto packed = readPackText(mounted->files, ScriptWarpsId);
  if (!packed) {
    std::println(stderr, "dwx: {}: {}", ScriptWarpsId, packed.error().message);
    return ExitFailed;
  }
  int exit = ExitOk;
  const std::string difference = firstDifference(*packed, derived->yaml);
  if (difference.empty()) {
    std::println("{}", core::formatMessage(messages::ScriptWarpsMatch, ScriptWarpsId,
                                           derived->warps, derived->modules));
  } else {
    std::println("{}", core::formatMessage(messages::ScriptWarpsDiffer, ScriptWarpsId, difference));
    exit = ExitUnknown;
  }
  // field/npc_spawns, when the packs have it (content extracted before it existed has none).
  auto spawnsId = assets::AssetId::parse(NpcSpawnsId);
  if (!spawnsId || mounted->files.resolve(*spawnsId) == nullptr) {
    std::println("{}", core::formatMessage(messages::NpcSpawnsNotPacked, NpcSpawnsId));
    return exit;
  }
  auto packedSpawns = readPackText(mounted->files, NpcSpawnsId);
  if (!packedSpawns) {
    std::println(stderr, "dwx: {}: {}", NpcSpawnsId, packedSpawns.error().message);
    return ExitFailed;
  }
  const std::string spawnsDifference = firstDifference(*packedSpawns, derived->spawnsYaml);
  if (spawnsDifference.empty()) {
    std::println("{}", core::formatMessage(messages::NpcSpawnsMatch, NpcSpawnsId, derived->spawns,
                                           derived->modules));
    return exit;
  }
  std::println("{}", core::formatMessage(messages::NpcSpawnsDiffer, NpcSpawnsId, spawnsDifference));
  return ExitUnknown;
}

} // namespace dwe::dwx
