#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "exe/TableReferences.hpp"

namespace dwe::formats::exe {

using core::YamlNode;

namespace {

using yaml::boolean;
using yaml::null;
using yaml::number;
using yaml::numbers;
using yaml::quoted;

constexpr std::uint16_t AlwaysTrigger = 0xFFFF;
constexpr std::size_t MedalDescriptionLines = 3;

YamlNode oneBased(std::int8_t id) {
  return id > 0 ? number(id - 1) : null();
}

} // namespace

YamlNode tournamentsDocument(const ExeTournamentTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.tournamentNames.size(); ++i) {
    YamlNode node = YamlNode::mapping();
    node.set("id", quoted(refs.ids().tournaments[i]));
    node.set("index", number(i));
    node.set("name", refs.text(tables.tournamentNames[i], std::format("TOURNAMENT_NAMES[{}]", i)));
    node.set("grade",
             i < tables.tournamentGrades.size()
                 ? refs.text(tables.tournamentGrades[i], std::format("TOURNAMENT_GRADES[{}]", i))
                 : null());
    list.append(std::move(node));
  }
  YamlNode schedule = YamlNode::sequence();
  for (std::size_t day = 0; day < tables.tournamentSchedule.size(); ++day) {
    YamlNode held = YamlNode::sequence();
    for (const std::uint8_t id : tables.tournamentSchedule[day]) {
      if (id == NoneU8) {
        break;
      }
      held.append(refs.reference<std::uint8_t>(refs.ids().tournaments, id, std::nullopt,
                                               std::format("TOURNAMENT_SCHEDULE[{}]", day)));
    }
    YamlNode node = YamlNode::mapping();
    node.set("day", number(day));
    node.set("tournaments", std::move(held));
    schedule.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("tournaments", std::move(list));
  root.set("schedule", std::move(schedule));
  root.set("medal_ids", numbers(tables.tournamentMedalIds));
  return root;
}
YamlNode medalsDocument(const ExeTournamentTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.medalNames.size(); ++i) {
    YamlNode node = YamlNode::mapping();
    node.set("id", quoted(refs.ids().medals[i]));
    node.set("index", number(i));
    node.set("name", refs.text(tables.medalNames[i], std::format("MEDAL_NAMES[{}]", i)));
    YamlNode lines = YamlNode::sequence();
    for (std::size_t line = i * MedalDescriptionLines;
         line < (i + 1) * MedalDescriptionLines && line < tables.medalDescriptions.size(); ++line) {
      lines.append(
          refs.text(tables.medalDescriptions[line], std::format("MEDAL_DESCRIPTIONS[{}]", line)));
    }
    node.set("description", std::move(lines));
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("medals", std::move(list));
  return root;
}
YamlNode musicDocument(const ExeMusicTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.bgmTrackNames.size(); ++i) {
    YamlNode node = YamlNode::mapping();
    node.set("id", quoted(refs.ids().bgmTracks[i]));
    node.set("index", number(i));
    node.set("name", refs.text(tables.bgmTrackNames[i], std::format("BGM_TRACK_NAMES[{}]", i)));
    // MAIN_D_801303B8: the font and song the music menu plays for the entry.
    if (i < tables.jukeboxTracks.size()) {
      node.set("font", number(tables.jukeboxTracks[i].font));
      node.set("track", number(tables.jukeboxTracks[i].track));
    }
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("bgm_tracks", std::move(list));
  root.set("enemy_music_mapping", numbers(tables.enemyMusicMapping));
  const MusicCode& code = tables.musicCode;
  if (!code.fieldOverrides.empty()) {
    YamlNode overrides = YamlNode::sequence();
    for (const FieldMusicOverride& entry : code.fieldOverrides) {
      YamlNode node = YamlNode::mapping();
      node.set("mode", number(entry.mode));
      node.set("font", number(entry.font));
      node.set("track", number(entry.track));
      overrides.append(std::move(node));
    }
    root.set("field_overrides", std::move(overrides));
  }
  if (code.battle) {
    const BattleMusicCode& battle = *code.battle;
    YamlNode node = YamlNode::mapping();
    node.set("font", number(battle.font));
    node.set("boss", refs.digimonRef(battle.bossType, "music battle boss"));
    node.set("boss_track", number(battle.bossTrack));
    node.set("scripted_track", number(battle.scriptedTrack));
    node.set("default_track", number(battle.defaultTrack));
    node.set("first_enemy_type", number(battle.firstEnemyType));
    node.set("end_enemy_type", number(battle.endEnemyType));
    root.set("battle", std::move(node));
  }
  return root;
}
YamlNode mapsDocument(const ExeWorldTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.mapEntries.size(); ++i) {
    const MapEntry& entry = tables.mapEntries[i];
    const std::string where = std::format("MAP_ENTRIES[{}]", i);
    YamlNode node = YamlNode::mapping();
    node.set("id", quoted(refs.ids().maps[i]));
    node.set("index", number(i));
    node.set("filename", refs.text(entry.filename, where));
    node.set("images_8bpp", number(entry.num8bppImages));
    node.set("images_4bpp", number(entry.num4bppImages));
    node.set("flags", number(entry.flags));
    node.set("sound_id", number(entry.flags & MapEntryFlags::SoundIdMask));
    node.set("fixed_time_of_day", boolean((entry.flags & MapEntryFlags::NoTimeOfDay) != 0));
    node.set("has_npcs", boolean((entry.flags & MapEntryFlags::HasNpcs) != 0));
    node.set("doors", oneBased(entry.doorsId));
    node.set("toilet", oneBased(entry.toiletId));
    node.set("loading_name", number(entry.loadingName));
    list.append(std::move(node));
  }
  YamlNode doors = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.doorMapData.size(); ++i) {
    const DoorMapData& door = tables.doorMapData[i];
    YamlNode slots = YamlNode::sequence();
    for (std::size_t slot = 0; slot < door.modelId.size(); ++slot) {
      YamlNode node = YamlNode::mapping();
      node.set("model_id", door.modelId[slot] < 0 ? null() : number(door.modelId[slot]));
      node.set("position", yaml::vector3(door.posX[slot], door.posY[slot], door.posZ[slot]));
      node.set("rotation", number(door.rotation[slot]));
      slots.append(std::move(node));
    }
    YamlNode node = YamlNode::mapping();
    node.set("index", number(i));
    node.set("doors", std::move(slots));
    doors.append(std::move(node));
  }
  YamlNode toilets = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.toiletData.size(); ++i) {
    const ToiletData& toilet = tables.toiletData[i];
    YamlNode node = YamlNode::mapping();
    node.set("index", number(i));
    node.set("x1", number(toilet.posX1));
    node.set("z1", number(toilet.posY1));
    node.set("x2", number(toilet.posX2));
    node.set("z2", number(toilet.posY2));
    toilets.append(std::move(node));
  }
  YamlNode names = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.mapNames.size(); ++i) {
    names.append(refs.text(tables.mapNames[i], std::format("MAP_NAME_PTR[{}]", i)));
  }
  YamlNode lights = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.mapLightUpdateData.size(); ++i) {
    const MapLightUpdateData& light = tables.mapLightUpdateData[i];
    YamlNode node = YamlNode::mapping();
    node.set("map", refs.reference<std::uint8_t>(refs.ids().maps, light.mapId, std::nullopt,
                                                 std::format("MAP_LIGHT_UPDATE_DATA[{}]", i)));
    node.set("mode", number(light.mode));
    node.set("start_id", number(light.startId));
    node.set("count", number(light.count));
    node.set("trigger", light.trigger == AlwaysTrigger ? null() : number(light.trigger));
    lights.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("maps", std::move(list));
  root.set("doors", std::move(doors));
  root.set("toilets", std::move(toilets));
  root.set("map_names", std::move(names));
  root.set("light_updates", std::move(lights));
  return root;
}

} // namespace dwe::formats::exe
