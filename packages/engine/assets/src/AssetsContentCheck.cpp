#include <AssetsContentCheck.hpp>
#include <AssetsImage.hpp>
#include <AssetsMapAmbience.hpp>
#include <AssetsMapPatch.hpp>
#include <AssetsMediaHeaders.hpp>
#include <AssetsMessages.hpp>
#include <AssetsModel.hpp>
#include <AssetsNewGameStats.hpp>
#include <AssetsPngOnlyImages.hpp>
#include <AssetsSound.hpp>
#include <AssetsTableKinds.hpp>
#include <AssetsTexture.hpp>
#include <AssetsWebp.hpp>
#include <ContentId.hpp>
#include <CoreParallel.hpp>
#include <CoreYaml.hpp>
#include <DigimonTable.hpp>
#include <EvolutionChart.hpp>
#include <EvolutionTable.hpp>
#include <ItemEffectTable.hpp>
#include <ItemTable.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <MapLayers.hpp>
#include <MapTable.hpp>
#include <ModelData.hpp>
#include <MoveTable.hpp>
#include <NewGameStory.hpp>
#include <RaiseTable.hpp>
#include <ShopTable.hpp>
#include <TableComposition.hpp>
#include <TextTable.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "map/MapFiguresOf.hpp"

namespace dwe::assets {

namespace {

using Opener = core::Result<void> (*)(std::span<const std::byte>);

// The map table the game reads (map_table.cpp: loadMapTable).
constexpr std::string_view MapTableId = "data/maps";

// The most threads the check uses. Assets are independent, so they are opened in parallel.
constexpr unsigned CheckMaxThreads = 16;

// Turns the result of a reader into success or its error, dropping what it read.
template <auto Reader>
core::Result<void> discardValue(std::span<const std::byte> bytes) {
  if (auto read = Reader(bytes); !read) {
    return std::unexpected{read.error()};
  }
  return {};
}

// The item and move tables as a check reads them: the numbers the engine gave do not change what is
// checked.
core::Result<ItemTable> parseItems(std::string_view yaml) {
  return parseItemTable(yaml);
}

core::Result<MoveTable> parseMoves(std::string_view yaml) {
  return parseMoveTable(yaml);
}

core::Result<MapTable> parseMaps(std::string_view yaml) {
  return parseMapTable(yaml);
}

// Turns the result of a reader of text into success or its error, dropping what it read.
template <auto Reader>
core::Result<void> discardParsed(std::span<const std::byte> bytes) {
  if (auto read =
          Reader(std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
      !read) {
    return std::unexpected{read.error()};
  }
  return {};
}

// Transcodes a cooked texture to BC7, as the engine loads it on every GPU that samples BC7.
core::Result<void> checkKtx2(std::span<const std::byte> bytes) {
  if (auto texture = decodeKtx2(bytes, TexelEncoding::Bc7); !texture) {
    return std::unexpected{texture.error()};
  }
  return {};
}

core::Result<void> openYaml(std::span<const std::byte> bytes) {
  const std::string_view text{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
  if (auto document = core::parseYaml(text); !document) {
    return std::unexpected{document.error()};
  }
  return {};
}

// Text read by a library (RmlUi documents and style sheets, Lua, licence notes): it must be UTF-8.
core::Result<void> openText(std::span<const std::byte> bytes) {
  std::size_t i = 0;
  while (i < bytes.size()) {
    const auto lead = static_cast<unsigned char>(bytes[i]);
    std::size_t length = 1;
    if (lead >= 0xF0U && lead <= 0xF4U) {
      length = 4;
    } else if (lead >= 0xE0U) {
      length = 3;
    } else if (lead >= 0xC2U && lead <= 0xDFU) {
      length = 2;
    } else if (lead >= 0x80U) {
      return core::fail(std::format("not UTF-8 text: byte {} starts no character", i));
    }
    if (lead >= 0xF5U || i + length > bytes.size()) {
      return core::fail(std::format("not UTF-8 text: byte {} starts no character", i));
    }
    for (std::size_t k = 1; k < length; ++k) {
      if ((static_cast<unsigned char>(bytes[i + k]) & 0xC0U) != 0x80U) {
        return core::fail(std::format("not UTF-8 text: byte {} starts no character", i));
      }
    }
    i += length;
  }
  return {};
}

// A TrueType or OpenType font, which the UI hands to FreeType: checks its signature.
core::Result<void> openFont(std::span<const std::byte> bytes) {
  constexpr std::array<std::array<unsigned char, 4>, 4> Signatures{{
      {0x00, 0x01, 0x00, 0x00},
      {'O', 'T', 'T', 'O'},
      {'t', 'r', 'u', 'e'},
      {'t', 't', 'c', 'f'},
  }};
  constexpr std::size_t HeaderSize = 12;
  if (bytes.size() >= HeaderSize) {
    for (const auto& signature : Signatures) {
      if (std::ranges::equal(bytes.first(4), signature, [](std::byte a, unsigned char b) {
            return static_cast<unsigned char>(a) == b;
          })) {
        return {};
      }
    }
  }
  return core::fail("not a TrueType or OpenType font");
}

constexpr std::array<std::pair<std::string_view, Opener>, 20> Openers = {{
    {"png", discardValue<decodePng>},
    {"webp", discardValue<decodeWebp>},
    {"ktx2", checkKtx2},
    {"glb", discardValue<parseModel>},
    {"gltf", discardValue<readModel>},
    {"yaml", openYaml},
    {"wav", discardValue<readWavHeader>},
    {"opus", discardValue<decodeOpus>},
    {"ogg", discardValue<decodeOpus>},
    {"sf2", discardValue<readSoundFontHeader>},
    {"mid", discardValue<readMidiHeader>},
    {"y4m", discardValue<readY4mHeader>},
    {"ivf", discardValue<readIvfHeader>},
    {"rml", openText},
    {"rcss", openText},
    {"lua", openText},
    {"txt", openText},
    {"ttf", openFont},
    {"otf", openFont},
    {"ttc", openFont},
}};

// The YAML documents the game reads with a reader of their own, which is strict about their keys
// and values.
constexpr std::array<std::pair<std::string_view, Opener>, 18> DocumentReaders = {{
    {"map/*/data", discardParsed<parseMapDocument>},
    {"map/*/*/data", discardParsed<parseMapDocument>},
    {"map/*/patch", discardParsed<checkMapPatch>},
    {"map/*/*/patch", discardParsed<checkMapPatch>},
    {"map/*/layers", discardParsed<parseMapLayers>},
    {"map/*/*/layers", discardParsed<parseMapLayers>},
    {"data/digimon", discardParsed<parseDigimonTable>},
    {"data/raise", discardParsed<parseRaiseTable>},
    {"data/maps", discardParsed<parseMaps>},
    {"data/items", discardParsed<parseItems>},
    {"data/moves", discardParsed<parseMoves>},
    {"data/evolution", discardParsed<parseEvolutionTable>},
    {"data/evolution_chart", discardParsed<parseEvolutionChart>},
    {"data/evolution_chart_detail", discardParsed<parseChartDetailLayout>},
    {"data/item_effects", discardParsed<parseItemEffectTable>},
    {"data/shops", discardParsed<parseShopTable>},
    {"data/new_game_stats", discardParsed<parseNewGameStats>},
    {"data/new_game_story", discardParsed<parseNewGameStory>},
}};

// The strict reader of each kind of content table (table_kinds.hpp) but the Digimon table's, by its
// role.
constexpr std::array<std::pair<std::string_view, Opener>, 6> TableReaders = {{
    {"raise", discardParsed<parseRaiseTable>},
    {"maps", discardParsed<parseMaps>},
    {"items", discardParsed<parseItems>},
    {"item_effects", discardParsed<parseItemEffectTable>},
    {"moves", discardParsed<parseMoves>},
    {"evolution", discardParsed<parseEvolutionTable>},
}};

// Opens an asset as the game reads it: an image the game reads from its PNG with that reader, else
// by its id.
core::Result<void> openAssetAsGameReads(const AssetId& id, std::string_view extension,
                                        std::span<const std::byte> bytes) {
  // TODO: pass the image's _meta once a declaration in it can exempt the image, read from the
  // same pack as the image so another pack's metadata cannot exempt it.
  if (const std::optional<PngReading> reading = pngReadingOf(id, nullptr)) {
    return openPngOnlyImage(*reading, extension, bytes);
  }
  return openAsset(id, extension, bytes);
}

// A map as the game loads it, its data with the packs' patches (map_patch.hpp): whether the patches
// apply, checked at the map's data, and whether a patch has a map to apply to, at the patch.
core::Result<void> checkPatchedMap(const VirtualFileSystem& fileSystem, const AssetId& id) {
  const std::optional<std::string> mapId = mapIdOfAsset(id);
  if (!mapId) {
    return {};
  }
  if (isMapPatchId(id)) {
    const auto dataId = mapDataId(*mapId);
    if (!dataId || fileSystem.resolve(*dataId) == nullptr) {
      return core::fail(messages::formatMessage(messages::MapPatchWithoutData, *mapId));
    }
    return {};
  }
  if (mapPatchSources(fileSystem, *mapId).empty()) {
    return {};
  }
  if (auto map = loadMapDocument(fileSystem, *mapId); !map) {
    return std::unexpected{map.error()};
  }
  return {};
}

// A map a pack adds (`pack:name`) needs both halves the game reads, its entry in the composed
// data/maps and its data, and a background in its own folder or its `assets_from` map's; checked at
// the map's data and at data/maps.
core::Result<void> checkAddedMaps(const VirtualFileSystem& fileSystem, const AssetId& id) {
  if (id.str() == MapTableId) {
    auto table = loadMapTable(fileSystem);
    if (!table) {
      return {};
    }
    for (const MapEntry& entry : table->maps) {
      const auto dataId = mapDataId(entry.id);
      if (!entry.originalIndex && (!dataId || fileSystem.resolve(*dataId) == nullptr)) {
        return core::fail(messages::formatMessage(messages::AddedMapWithoutData, entry.id));
      }
    }
    return {};
  }
  const std::optional<std::string> mapId = mapIdOfAsset(id);
  if (!mapId || isMapPatchId(id)) {
    return {};
  }
  if (const auto added = ContentId::parse(*mapId); !added || !added->isNamespaced()) {
    return {};
  }
  if (auto table = loadMapTable(fileSystem); table && table->find(*mapId) == nullptr) {
    return core::fail(messages::formatMessage(messages::AddedMapWithoutEntry, *mapId));
  }
  auto map = loadMapDocument(fileSystem, *mapId);
  if (!map) {
    return std::unexpected{map.error()};
  }
  if (map->assets.backgrounds.empty()) {
    return core::fail(messages::formatMessage(messages::MapWithoutBackground, *mapId,
                                              contentAssetPath(mapAssetsOf(*map))));
  }
  return {};
}

// A map that shares another's figures, checked at its own data: only the text of the few that have
// the key is read again with that map.
core::Result<void> checkSharedFigures(const VirtualFileSystem& fileSystem, const AssetId& id,
                                      std::span<const std::byte> bytes) {
  const std::optional<std::string> mapId = mapIdOfAsset(id);
  const std::string_view text{reinterpret_cast<const char*>(bytes.data()), bytes.size()};
  if (!mapId || isMapPatchId(id) || !text.contains(FiguresOfKey)) {
    return {};
  }
  return checkFiguresOf(fileSystem, *mapId);
}

using ComposedTables = std::vector<std::pair<AssetId, const TableKind*>>;

const TableKind* kindOf(const ComposedTables& tables, const AssetId& id) {
  const auto found = std::ranges::find(
      tables, id, [](const auto& table) -> const AssetId& { return table.first; });
  return found == tables.end() ? nullptr : found->second;
}

// The bytes of an asset as the game reads them: a content table composed entry by entry, else the
// file that wins.
core::Result<std::vector<std::byte>> readAsGameReads(const VirtualFileSystem& fileSystem,
                                                     const AssetId& id, const TableKind* kind) {
  if (kind == nullptr) {
    return fileSystem.read(id);
  }
  auto text = readComposedTable(fileSystem, id, *kind->composition);
  if (!text) {
    return std::unexpected{text.error()};
  }
  const auto bytes = std::as_bytes(std::span{*text});
  return std::vector<std::byte>{bytes.begin(), bytes.end()};
}

// Opens a content table with the strict reader of its kind, whatever id a ruleset gave it; a
// Digimon table's new Digimon must have their model contracts.
core::Result<void> openTable(const VirtualFileSystem& fileSystem, const TableKind& kind,
                             std::span<const std::byte> bytes) {
  if (auto parsed = openYaml(bytes); !parsed) {
    return parsed;
  }
  if (kind.composition == &DigimonComposition) {
    auto table = parseDigimonTable(
        std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    if (!table) {
      return std::unexpected{table.error()};
    }
    return requireNewSpeciesContracts(fileSystem, *table);
  }
  const auto reader =
      std::ranges::find(TableReaders, kind.role, [](const auto& entry) { return entry.first; });
  return reader == TableReaders.end() ? core::Result<void>{} : reader->second(bytes);
}

} // namespace

core::Result<void> openAsset(std::string_view extension, std::span<const std::byte> bytes) {
  for (const auto& [known, opener] : Openers) {
    if (known == extension) {
      return opener(bytes);
    }
  }
  return core::fail(std::format("the engine has no reader for .{} files", extension));
}

core::Result<void> openAsset(const AssetId& id, std::string_view extension,
                             std::span<const std::byte> bytes) {
  if (auto opened = openAsset(extension, bytes); !opened || extension != "yaml") {
    return opened;
  }
  if (const std::optional<TextTableName> table = textTableOf(id)) {
    if (auto texts = parseTextTable(
            *table, std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
        !texts) {
      return std::unexpected{texts.error()};
    }
    return {};
  }
  for (const auto& [pattern, reader] : DocumentReaders) {
    if (matchesIdPattern(pattern, id)) {
      return reader(bytes);
    }
  }
  return {};
}

std::vector<ContentProblem> checkContent(const VirtualFileSystem& fileSystem,
                                         std::vector<ContentProblem>* passedAlone) {
  const std::vector<AssetId> ids = fileSystem.ids();
  const ComposedTables tables = composedTablesOf(fileSystem);
  const auto check = [&](const AssetId& id) -> std::optional<ContentProblem> {
    const AssetSource* source = fileSystem.resolve(id);
    const TableKind* kind = kindOf(tables, id);
    auto bytes = readAsGameReads(fileSystem, id, kind);
    if (!bytes) {
      return ContentProblem{
          .id = id, .file = pathText(source->file), .message = bytes.error().message};
    }
    const std::string extension = source->file.extension().string();
    const auto opened =
        kind != nullptr
            ? openTable(fileSystem, *kind, *bytes)
            : openAssetAsGameReads(
                  id, std::string_view{extension}.substr(extension.empty() ? 0 : 1), *bytes);
    if (!opened) {
      return ContentProblem{
          .id = id, .file = pathText(source->file), .message = opened.error().message};
    }
    if (auto patched = checkPatchedMap(fileSystem, id); !patched) {
      return ContentProblem{
          .id = id, .file = pathText(source->file), .message = patched.error().message};
    }
    if (auto added = checkAddedMaps(fileSystem, id); !added) {
      return ContentProblem{
          .id = id, .file = pathText(source->file), .message = added.error().message};
    }
    if (auto ambience = checkAmbience(fileSystem, id); !ambience) {
      return ContentProblem{
          .id = id, .file = pathText(source->file), .message = ambience.error().message};
    }
    if (auto shared = checkSharedFigures(fileSystem, id, *bytes); !shared) {
      return ContentProblem{
          .id = id, .file = pathText(source->file), .message = shared.error().message};
    }
    if (auto layered = checkMapLayers(fileSystem, id, MapArt::Classic); !layered) {
      return ContentProblem{
          .id = id, .file = pathText(source->file), .message = layered.error().message};
    }
    return std::nullopt;
  };
  std::vector<std::optional<ContentProblem>> found(ids.size());
  core::runInParallel(ids.size(), CheckMaxThreads,
                      [&](std::size_t i) { found[i] = check(ids[i]); });
  std::vector<ContentProblem> problems;
  for (std::size_t i = 0; i < ids.size(); ++i) {
    std::optional<ContentProblem>& first = found[i];
    if (!first) {
      continue;
    }
    // Once more alone: a broken asset fails again, one that failed only beside the others did not.
    if (std::optional<ContentProblem> again = check(ids[i])) {
      problems.push_back(std::move(*again));
    } else if (passedAlone != nullptr) {
      passedAlone->push_back(std::move(*first));
    }
  }
  return problems;
}

} // namespace dwe::assets
