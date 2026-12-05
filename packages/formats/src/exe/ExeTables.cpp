#include <ExeTables.hpp>

#include <bytes/byte_cursor.hpp>

#include <algorithm>
#include <format>
#include <string_view>
#include <utility>

#include "exe/ExeTableReads.hpp"

namespace dwe::formats::exe {

namespace {

using table_reads::ByteCursor;
using table_reads::InlineNameSize;
using table_reads::readArray;
using table_reads::readFixedString;
using table_reads::readNamedStringTable;
using table_reads::readRecords;
using table_reads::readScalars;

} // namespace

core::Result<std::vector<std::string>> readStringTable(const MemoryImage& image,
                                                       const TableLocation& table) {
  return readNamedStringTable(image, table, std::format("string table at 0x{:08X}", table.address));
}

core::Result<std::vector<DigimonPara>> readDigimonData(const MemoryImage& image,
                                                       const ExecutableLayout& layout) {
  const std::size_t nameSize = layout.inlineNames ? InlineNameSize : 0;
  return readRecords<DigimonPara>(
      image, layout.digimonData, "DIGIMON_DATA", nameSize + 0x20, [&](ByteCursor& c) {
        DigimonPara para;
        para.name = readFixedString(c, nameSize);
        para.boneCount = c.i32();
        para.radius = c.i16();
        para.height = c.i16();
        para.type = c.u8();
        para.level = c.u8();
        para.special = readArray<std::uint8_t, 3>([&] { return c.u8(); });
        para.dropItem = c.u8();
        para.dropChance = c.u8();
        para.moves = readArray<std::uint8_t, 16>([&] { return c.u8(); });
        return para;
      });
}

core::Result<std::vector<std::vector<SkeletonBone>>>
readDigimonSkeletons(const MemoryImage& image, const ExecutableLayout& layout,
                     const std::vector<DigimonPara>& digimonData) {
  auto pointers = readScalars<std::uint32_t>(image, layout.digimonSkeletons, "DIGIMON_SKELETONS");
  if (!pointers) {
    return std::unexpected{pointers.error()};
  }
  if (pointers->size() != digimonData.size()) {
    return core::fail(std::format("DIGIMON_SKELETONS has {} entries but DIGIMON_DATA has {}",
                                  pointers->size(), digimonData.size()));
  }
  std::vector<std::vector<SkeletonBone>> skeletons;
  skeletons.reserve(pointers->size());
  for (std::size_t type = 0; type < pointers->size(); ++type) {
    const std::int32_t boneCount = digimonData[type].boneCount;
    if (boneCount < 0) {
      return core::fail(std::format("DIGIMON_DATA[{}] has a negative bone count", type));
    }
    std::vector<SkeletonBone>& skeleton = skeletons.emplace_back();
    if (boneCount == 0) {
      continue; // unused types have no bones and a null pointer
    }
    auto bones = image.bytesAt((*pointers)[type], static_cast<std::size_t>(boneCount) * 2);
    if (!bones) {
      return core::fail(std::format("DIGIMON_SKELETONS[{}]: {}", type, bones.error().message));
    }
    ByteCursor cursor{*bones};
    for (std::int32_t bone = 0; bone < boneCount; ++bone) {
      skeleton.push_back({.objIndex = cursor.i8(), .parentIndex = cursor.i8()});
    }
  }
  return skeletons;
}

core::Result<std::vector<Move>> readMoveData(const MemoryImage& image,
                                             const ExecutableLayout& layout) {
  return readRecords<Move>(image, layout.moveData, "MOVE_DATA", 16, [](ByteCursor& c) {
    return Move{.distance = c.i32(),
                .power = c.i16(),
                .mpCost = c.u8(),
                .iframes = c.u8(),
                .range = c.u8(),
                .special = c.u8(),
                .status = c.u8(),
                .accuracy = c.u8(),
                .statusChance = c.u8(),
                .unknown0D = c.u8(),
                .unknown0E = c.u8(),
                .unknown0F = c.u8()};
  });
}

core::Result<std::vector<Item>> readItemPara(const MemoryImage& image,
                                             const ExecutableLayout& layout) {
  const std::size_t nameSize = layout.inlineNames ? InlineNameSize : 0;
  return readRecords<Item>(image, layout.itemPara, "ITEM_PARA", nameSize + 12, [&](ByteCursor& c) {
    Item item;
    item.name = readFixedString(c, nameSize);
    item.value = c.i32();
    item.meritValue = c.u16();
    item.sortingValue = c.i16();
    item.itemColor = c.u8();
    item.droppable = c.u8();
    item.unknown1E = c.u16();
    return item;
  });
}

core::Result<std::vector<EvoRequirements>>
readEvolutionRequirements(const MemoryImage& image, const ExecutableLayout& layout) {
  return readRecords<EvoRequirements>(image, layout.evolutionRequirements, "EVOLUTION_REQS", 28,
                                      [](ByteCursor& c) {
                                        return EvoRequirements{.digimon = c.i16(),
                                                               .hp = c.i16(),
                                                               .mp = c.i16(),
                                                               .offense = c.i16(),
                                                               .defense = c.i16(),
                                                               .speed = c.i16(),
                                                               .brain = c.i16(),
                                                               .care = c.i16(),
                                                               .weight = c.i16(),
                                                               .discipline = c.i16(),
                                                               .happiness = c.i16(),
                                                               .battles = c.i16(),
                                                               .techs = c.i16(),
                                                               .flags = c.i8()};
                                      });
}

core::Result<std::vector<EvoStatsGains>> readEvolutionStatsGains(const MemoryImage& image,
                                                                 const ExecutableLayout& layout) {
  return readRecords<EvoStatsGains>(image, layout.evolutionStatsGains, "EVOLUTION_STATS_GAINS", 14,
                                    [](ByteCursor& c) {
                                      return EvoStatsGains{.hp = c.i16(),
                                                           .mp = c.i16(),
                                                           .offense = c.i16(),
                                                           .defense = c.i16(),
                                                           .speed = c.i16(),
                                                           .brains = c.i16(),
                                                           .targetDigimon = c.i16()};
                                    });
}

core::Result<std::vector<EvolutionPath>> readEvolutionPaths(const MemoryImage& image,
                                                            const ExecutableLayout& layout) {
  return readRecords<EvolutionPath>(image, layout.evolutionPaths, "EVOLUTION_PATHS", 11,
                                    [](ByteCursor& c) {
                                      EvolutionPath path;
                                      path.from = readArray<std::int8_t, 5>([&] { return c.i8(); });
                                      path.to = readArray<std::int8_t, 6>([&] { return c.i8(); });
                                      return path;
                                    });
}

core::Result<std::vector<EvolutionChartEntry>> readEvolutionChart(const MemoryImage& image,
                                                                  const ExecutableLayout& layout) {
  auto entries = readRecords<EvolutionChartEntry>(
      image, layout.evolutionChart, "EVO_CHART_BOXES", 8, [](ByteCursor& c) {
        EvolutionChartEntry entry{
            .x = c.i16(), .y = c.i16(), .u = c.u8(), .v = c.u8(), .palette = c.u8()};
        c.skip(1);
        return entry;
      });
  if (!entries)
    return std::unexpected{entries.error()};
  for (const auto& entry : *entries) {
    if (entry.x < 0 || entry.x > 304 || entry.y < 0 || entry.y > 224 || entry.u > 224 ||
        entry.v > 240 || entry.palette > 4)
      return core::fail("EVO_CHART_BOXES contains an invalid viewport position or icon reference");
  }
  return entries;
}

core::Result<EvolutionChartDetail> readChartDetail(const MemoryImage& image,
                                                   const ExecutableLayout& layout) {
  constexpr std::size_t DetailBytes = 564;
  auto bytes = image.bytesAt(layout.evolutionChartDetail.address, DetailBytes);
  if (!bytes)
    return std::unexpected{bytes.error()};
  ByteCursor cursor{*bytes};
  EvolutionChartDetail detail;
  for (auto& line : detail.lines) {
    for (auto& coordinate : line) {
      coordinate = cursor.i16();
      if (coordinate < -320 || coordinate > 320)
        return core::fail("Chart detail line is outside its canvas");
    }
  }
  for (auto& color : detail.colors)
    for (auto& channel : color)
      channel = cursor.u8();
  for (auto& sprite : detail.sprites) {
    for (auto& coordinate : sprite) {
      coordinate = cursor.i16();
      if (coordinate < -320 || coordinate > 320)
        return core::fail("Chart detail sprite is outside its canvas");
    }
    cursor.skip(4);
  }
  for (auto& inset : detail.insets) {
    for (auto& value : inset)
      value = cursor.i16();
    if (inset[0] < 0 || inset[1] < 0 || inset[2] <= 0 || inset[3] <= 0 ||
        inset[0] + inset[2] > 320 || inset[1] + inset[3] > 240)
      return core::fail("Chart detail inset is outside its canvas");
  }
  return detail;
}

core::Result<std::vector<RaiseData>> readRaiseData(const MemoryImage& image,
                                                   const ExecutableLayout& layout) {
  return readRecords<RaiseData>(image, layout.raiseData, "RAISE_DATA", 28, [](ByteCursor& c) {
    RaiseData raise;
    raise.hungerTimes = readArray<std::int8_t, 8>([&] { return c.i8(); });
    raise.energyCap = c.u8();
    raise.energyThreshold = c.u8();
    raise.energyUsage = c.u8();
    c.skip(1); // alignment of poopTimer
    raise.poopTimer = c.i16();
    raise.unknown0E = c.i16();
    raise.poopSize = c.u8();
    raise.favoriteFood = c.u8();
    raise.sleepCycle = c.u8();
    raise.favoredRegion = c.u8();
    raise.trainingType = c.u8();
    raise.defaultWeight = c.u8();
    raise.viewX = c.i16();
    raise.viewY = c.i16();
    raise.viewZ = c.i16();
    return raise;
  });
}

core::Result<std::vector<CardData>> readCardData(const MemoryImage& image,
                                                 const ExecutableLayout& layout) {
  return readRecords<CardData>(image, layout.cardData, "CARD_DATA", 4, [](ByteCursor& c) {
    return CardData{.digimonId = c.u8(), .spriteId = c.u8(), .meritValue = c.i16()};
  });
}

core::Result<std::vector<MapEntry>> readMapEntries(const MemoryImage& image,
                                                   const ExecutableLayout& layout) {
  return readRecords<MapEntry>(image, layout.mapEntries, "MAP_ENTRIES", 16, [](ByteCursor& c) {
    MapEntry entry;
    entry.filename = readFixedString(c, 10);
    entry.num8bppImages = c.i8();
    entry.num4bppImages = c.i8();
    entry.flags = c.u8();
    entry.doorsId = c.i8();
    entry.toiletId = c.i8();
    entry.loadingName = c.i8();
    return entry;
  });
}

core::Result<std::vector<DoorMapData>> readDoorMapData(const MemoryImage& image,
                                                       const ExecutableLayout& layout) {
  return readRecords<DoorMapData>(image, layout.doorMapData, "DOOR_MAPDATA", 54, [](ByteCursor& c) {
    DoorMapData door;
    door.modelId = readArray<std::int8_t, 6>([&] { return c.i8(); });
    const auto readSix = [&] { return readArray<std::int16_t, 6>([&] { return c.i16(); }); };
    door.posX = readSix();
    door.posY = readSix();
    door.posZ = readSix();
    door.rotation = readSix();
    return door;
  });
}

core::Result<std::vector<ToiletData>> readToiletData(const MemoryImage& image,
                                                     const ExecutableLayout& layout) {
  return readRecords<ToiletData>(image, layout.toiletData, "TOILET_DATA", 8, [](ByteCursor& c) {
    return ToiletData{.posX1 = c.i16(), .posY1 = c.i16(), .posX2 = c.i16(), .posY2 = c.i16()};
  });
}

core::Result<std::vector<TransportTarget>> readTransportTargets(const MemoryImage& image,
                                                                const ExecutableLayout& layout) {
  return readRecords<TransportTarget>(
      image, layout.transportTargets, "BIRDRA_TRANSPORT_TARGETS", 8, [](ByteCursor& c) {
        return TransportTarget{
            .mapId = c.u8(), .exit = c.u8(), .trigger = c.u16(), .cost = c.u32()};
      });
}

core::Result<std::vector<MapLightUpdateData>>
readMapLightUpdateData(const MemoryImage& image, const ExecutableLayout& layout) {
  return readRecords<MapLightUpdateData>(image, layout.mapLightUpdateData, "MAP_LIGHT_UPDATE_DATA",
                                         8, [](ByteCursor& c) {
                                           return MapLightUpdateData{.mapId = c.u8(),
                                                                     .mode = c.u8(),
                                                                     .startId = c.i16(),
                                                                     .count = c.i16(),
                                                                     .trigger = c.u16()};
                                         });
}

core::Result<std::vector<MapSoundPara>> readMapSoundPara(const MemoryImage& image,
                                                         const ExecutableLayout& layout) {
  return readRecords<MapSoundPara>(
      image, layout.mapSoundPara, "MAP_SOUND_PARA", 4,
      [](ByteCursor& c) { return MapSoundPara{.sectorId = c.u16(), .sectorCount = c.u16()}; });
}

core::Result<std::vector<JukeboxTrack>> readJukeboxTracks(const MemoryImage& image,
                                                          const ExecutableLayout& layout) {
  return readRecords<JukeboxTrack>(
      image, layout.jukeboxTracks, "MAIN_D_801303B8", 2,
      [](ByteCursor& c) { return JukeboxTrack{.font = c.u8(), .track = c.u8()}; });
}

} // namespace dwe::formats::exe
