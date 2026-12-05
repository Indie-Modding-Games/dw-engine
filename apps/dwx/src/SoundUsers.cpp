#include "SoundUsers.hpp"

#include <CoreYaml.hpp>
#include <ExeTables.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "YamlScalars.hpp"

namespace dwe::dwx::sound {

namespace {

namespace exe = formats::exe;
using core::YamlNode;
using yaml::number;
using yaml::quoted;

constexpr std::size_t LastPartnerType =
    65; // loadPartnerSounds: other types take the fallback entry
constexpr std::size_t FallbackVlallEntry = 15;
constexpr std::uint8_t BattleMusicFont = 0x21;
constexpr std::size_t FirstEnemyMusicType = 0x43; // btl.c: loadBattleData
constexpr std::size_t EndEnemyMusicType = 0x70;

// The map sound slices that code loads by a fixed id, besides the slice of each map (MAP_ENTRIES
// flags).
struct FixedMapSound {
  std::size_t id = 0;
  std::string_view loader;
};

constexpr std::array FixedMapSounds = {
    FixedMapSound{.id = 0x10, .loader = "std/std_setup.c: STD_tournamentMain"},
    FixedMapSound{.id = 0x12, .loader = "main/evl.c: getEvoSequenceState"},
    FixedMapSound{.id = 0x13, .loader = "main/partner.c: partnerTickDying"},
    FixedMapSound{.id = 0x13, .loader = "dooa/dooa.c: DOOA_tickDissolve"},
    FixedMapSound{.id = 0x14, .loader = "main/script_interp.c: scriptInstruction64to7E, op 0x34"},
    FixedMapSound{.id = 0x15, .loader = "main/script_interp.c: scriptInstruction64to7E, op 0x33"},
};

// The battle music tracks btl.c: loadBattleData plays by number.
struct FixedTrack {
  std::uint8_t track = 0;
  std::string_view when;
};

constexpr std::array FixedBattleTracks = {
    FixedTrack{.track = 0, .when = "predefined battles"},
    FixedTrack{.track = 1, .when = "enemies outside ENEMY_MUSIC_MAPPING"},
    FixedTrack{.track = 3, .when = "when the second player entity is type 0x73"},
};

YamlNode namedTypes(const std::vector<std::size_t>& types, const GameTables& tables) {
  YamlNode list = YamlNode::sequence();
  for (const auto type : types) {
    YamlNode node = YamlNode::mapping();
    node.set("type", number(type));
    node.set("id", quoted(names::digimonSlug(&tables, type)));
    list.append(std::move(node));
  }
  return list;
}

// The creature types whose sounds a VBALL or VLALL entry holds.
void addTypeUsers(YamlNode& node, std::string_view name, std::size_t entry,
                  const GameTables& users) {
  const auto& ids =
      name == "vball" ? users.tables.digimonVballSoundIds : users.tables.digimonVlallSoundIds;
  std::vector<std::size_t> types;
  for (std::size_t type = 0; type < ids.size(); ++type) {
    const bool partnerRange = name == "vball" || (type >= 1 && type <= LastPartnerType);
    if (partnerRange && ids[type] == entry) {
      types.push_back(type);
    }
  }
  node.set("types", namedTypes(types, users));
  if (name == "vlall" && entry == FallbackVlallEntry) {
    node.set("fallback", quoted("every type outside 1-65 (sound.c: loadPartnerSounds)"));
  }
}

// The maps whose sound slice is an ESALL entry, and the code that loads it by a fixed id.
void addMapSoundUsers(YamlNode& node, std::size_t entry, const GameTables& users) {
  YamlNode maps = YamlNode::sequence();
  for (std::size_t map = 0; map < users.tables.mapEntries.size(); ++map) {
    const auto& mapEntry = users.tables.mapEntries[map];
    if (!std::cmp_equal(mapEntry.flags & exe::MapEntryFlags::SoundIdMask, entry) ||
        mapEntry.filename.empty()) {
      continue;
    }
    YamlNode mapNode = YamlNode::mapping();
    mapNode.set("map", number(map));
    if (map < users.ids.maps.size()) {
      mapNode.set("id", quoted(users.ids.maps[map]));
    }
    maps.append(std::move(mapNode));
  }
  node.set("maps", std::move(maps));
  YamlNode loaders = YamlNode::sequence();
  for (const auto& fixed : FixedMapSounds) {
    if (fixed.id == entry) {
      loaders.append(quoted(std::string{fixed.loader}));
    }
  }
  node.set("loaded_by", std::move(loaders));
}

} // namespace

// Who loads a sound bank, from the executable's tables.
YamlNode usedByNode(const BankPlace& place, const GameTables& users) {
  YamlNode node = YamlNode::mapping();
  const std::string_view name = place.file->name;
  const std::size_t entry = place.entry.value_or(0);
  if (name == "vball" || name == "vlall") {
    addTypeUsers(node, name, entry, users);
  } else if (name == "esall") {
    addMapSoundUsers(node, entry, users);
  }
  return node;
}

// What the original does with a single bank, by its file.
std::string_view singleBankUse(std::string_view name) {
  if (name == "ss") {
    return "system and menu sounds: playSound(0, v) and playSound2(0, v)";
  }
  if (name == "sl") {
    return "no literal call; only playSound with a variable bank or the animation opcode 0x4000 reach it";
  }
  return "replaces the map sounds in vab 8 for the VS mode and the arena overlays (sound.c: VSLoadSounds)";
}

YamlNode trackUsersNode(std::size_t font, std::size_t track, const GameTables& users) {
  YamlNode node = YamlNode::mapping();
  YamlNode jukebox = YamlNode::sequence();
  for (std::size_t i = 0; i < users.tables.jukeboxTracks.size(); ++i) {
    const auto& entry = users.tables.jukeboxTracks[i];
    if (entry.font == font && entry.track == track && i < users.ids.bgmTracks.size()) {
      jukebox.append(quoted(users.ids.bgmTracks[i]));
    }
  }
  node.set("jukebox", std::move(jukebox));
  if (font == BattleMusicFont) {
    std::vector<std::size_t> enemies;
    for (std::size_t type = FirstEnemyMusicType; type < EndEnemyMusicType; ++type) {
      const std::size_t index = type - FirstEnemyMusicType;
      if (index < users.tables.enemyMusicMapping.size() &&
          users.tables.enemyMusicMapping[index] == track) {
        enemies.push_back(type);
      }
    }
    node.set("battle_enemies", namedTypes(enemies, users));
    YamlNode fixed = YamlNode::sequence();
    for (const auto& battle : FixedBattleTracks) {
      if (battle.track == track) {
        fixed.append(quoted(std::format("btl.c: loadBattleData, {}", battle.when)));
      }
    }
    node.set("battle", std::move(fixed));
  }
  return node;
}

} // namespace dwe::dwx::sound
