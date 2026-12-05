#include <ExeTables.hpp>

#include <utility>

#include "exe/ExeTableReads.hpp"

namespace dwe::formats::exe {
namespace {

using table_reads::ByteCursor;
using table_reads::readArray;
using table_reads::readNamedStringTable;
using table_reads::readRecords;
using table_reads::readScalars;
using table_reads::store;

// The species' and the moves' tables.
bool readSpeciesAndMoveTables(const MemoryImage& image, const ExecutableLayout& layout,
                              ExecutableTables& tables, core::Error& error) {
  return store(readDigimonData(image, layout), tables.digimonData, error) &&
         store(readNamedStringTable(image, layout.digimonFileNames, "PTR_DIGIMON_FILE_NAMES"),
               tables.digimonFileNames, error) &&
         store(readDigimonSkeletons(image, layout, tables.digimonData), tables.digimonSkeletons,
               error) &&
         store(readMoveData(image, layout), tables.moveData, error) &&
         store(readNamedStringTable(image, layout.moveNames, "MOVE_NAMES"), tables.moveNames,
               error) &&
         store(
             readRecords<std::array<std::uint8_t, 3>>(
                 image, layout.moveLearnChances, "MOVE_LEARN_CHANCES", 3,
                 [](ByteCursor& c) { return readArray<std::uint8_t, 3>([&] { return c.u8(); }); }),
             tables.moveLearnChances, error);
}

// The items', evolutions' and cards' tables.
bool readItemEvolutionAndCardTables(const MemoryImage& image, const ExecutableLayout& layout,
                                    ExecutableTables& tables, core::Error& error) {
  return store(readItemPara(image, layout), tables.itemPara, error) &&
         store(readNamedStringTable(image, layout.itemDescriptions, "ITEM_DESCS"),
               tables.itemDescriptions, error) &&
         store(readScalars<std::uint8_t>(image, layout.itemCluts, "ITEM_CLUT_DATA"),
               tables.itemCluts, error) &&
         store(readEvolutionRequirements(image, layout), tables.evolutionRequirements, error) &&
         store(readEvolutionStatsGains(image, layout), tables.evolutionStatsGains, error) &&
         store(readEvolutionPaths(image, layout), tables.evolutionPaths, error) &&
         store(readRaiseData(image, layout), tables.raiseData, error) &&
         store(readCardData(image, layout), tables.cardData, error) &&
         store(readScalars<std::int32_t>(image, layout.cardPrices, "CARD_PRICES"),
               tables.cardPrices, error) &&
         store(readScalars<std::uint8_t>(image, layout.cardIconPalettes, "CARD_SPRITE_CLUT"),
               tables.cardIconPalettes, error);
}

// The tournaments' and medals' tables.
bool readTournamentTables(const MemoryImage& image, const ExeTournamentLayout& layout,
                          ExecutableTables& tables, core::Error& error) {
  return store(readNamedStringTable(image, layout.tournamentNames, "TOURNAMENT_NAMES"),
               tables.tournamentNames, error) &&
         store(readNamedStringTable(image, layout.tournamentGrades, "TOURNAMENT_GRADES"),
               tables.tournamentGrades, error) &&
         store(
             readRecords<std::array<std::uint8_t, 6>>(
                 image, layout.tournamentSchedule, "TOURNAMENT_SCHEDULE", 6,
                 [](ByteCursor& c) { return readArray<std::uint8_t, 6>([&] { return c.u8(); }); }),
             tables.tournamentSchedule, error) &&
         store(readScalars<std::uint16_t>(image, layout.tournamentMedalIds, "TOURNAMENT_MEDAL_IDS"),
               tables.tournamentMedalIds, error) &&
         store(readNamedStringTable(image, layout.medalNames, "MEDAL_NAMES"), tables.medalNames,
               error) &&
         store(readNamedStringTable(image, layout.medalDescriptions, "MEDAL_DESCRIPTIONS"),
               tables.medalDescriptions, error);
}

// The music's, shops' and maps' tables.
bool readMusicAndMapTables(const MemoryImage& image, const ExecutableLayout& layout,
                           ExecutableTables& tables, core::Error& error) {
  return store(readNamedStringTable(image, layout.bgmTrackNames, "BGM_TRACK_NAMES"),
               tables.bgmTrackNames, error) &&
         store(readScalars<std::uint8_t>(image, layout.enemyMusicMapping, "ENEMY_MUSIC_MAPPING"),
               tables.enemyMusicMapping, error) &&
         store(readMusicCode(image, layout), tables.musicCode, error) &&
         store(readScalars<std::int16_t>(image, layout.shopMaps, "SHOP_MAPS"), tables.shopMaps,
               error) &&
         store(readScalars<std::uint8_t>(image, layout.shopkeepDigimonTypes,
                                         "SHOPKEEP_DIGIMON_TYPES"),
               tables.shopkeepDigimonTypes, error) &&
         store(readMapEntries(image, layout), tables.mapEntries, error) &&
         store(readNamedStringTable(image, layout.mapNames, "MAP_NAME_PTR"), tables.mapNames,
               error) &&
         store(readDoorMapData(image, layout), tables.doorMapData, error) &&
         store(readToiletData(image, layout), tables.toiletData, error) &&
         store(readMapLightUpdateData(image, layout), tables.mapLightUpdateData, error);
}

// The sounds, item effects, transports and condition effects.
bool readSoundAndEffectTables(const MemoryImage& image, const ExecutableLayout& layout,
                              ExecutableTables& tables, core::Error& error) {
  return store(readScalars<std::uint8_t>(image, layout.digimonVlallSoundIds,
                                         "DIGIMON_VLALL_SOUND_ID"),
               tables.digimonVlallSoundIds, error) &&
         store(readScalars<std::uint8_t>(image, layout.digimonVballSoundIds,
                                         "DIGIMON_VBALL_SOUND_ID"),
               tables.digimonVballSoundIds, error) &&
         store(readMapSoundPara(image, layout), tables.mapSoundPara, error) &&
         store(readJukeboxTracks(image, layout), tables.jukeboxTracks, error) &&
         store(readItemEffects(image, layout), tables.itemEffects, error) &&
         store(readTransportTargets(image, layout), tables.transportTargets, error) &&
         store(
             readRecords<std::array<std::int16_t, 4>>(
                 image, layout.conditionFxOffsets, "CONDITION_FX_OFFSETS", 8,
                 [](ByteCursor& c) { return readArray<std::int16_t, 4>([&] { return c.i16(); }); }),
             tables.conditionFxOffsets, error);
}

} // namespace

core::Result<ExecutableTables> readExecutableTables(const MemoryImage& image,
                                                    const ExecutableLayout& layout) {
  ExecutableTables tables;
  core::Error error;
  // Older/custom layouts may not locate UI metadata yet; the existing gameplay tables still load.
  if (layout.evolutionChartDetail.located()) {
    auto detail = readChartDetail(image, layout);
    if (!detail)
      return std::unexpected{detail.error()};
    tables.evolutionChartDetail = std::move(*detail);
  }
  if (layout.evolutionChart.located() &&
      !store(readEvolutionChart(image, layout), tables.evolutionChart, error))
    return std::unexpected{error};
  const bool read = readSpeciesAndMoveTables(image, layout, tables, error) &&
                    readItemEvolutionAndCardTables(image, layout, tables, error) &&
                    readTournamentTables(image, layout, tables, error) &&
                    readMusicAndMapTables(image, layout, tables, error) &&
                    readSoundAndEffectTables(image, layout, tables, error);
  if (!read) {
    return std::unexpected{std::move(error)};
  }
  return tables;
}

} // namespace dwe::formats::exe
