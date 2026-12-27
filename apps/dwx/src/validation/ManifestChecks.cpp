#include "validation/ManifestChecks.hpp"

#include <AssetsImage.hpp>
#include <AssetsImageReplacement.hpp>
#include <AssetsLuaApi.hpp>
#include <CoreYaml.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>
#include <MapLayers.hpp>
#include <ModelData.hpp>
#include <PackManifest.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "validate.hpp"
#include "validation/BytesText.hpp"

namespace dwe::dwx::validation {

namespace {

constexpr std::string_view ManifestFile = "pack.yaml";

// The pack's Lua API and, for a mod, its layer.
void checkPackRights(const assets::MountedPack& pack, const std::vector<std::string>& scripted,
                     const std::string& manifest, ValidationLog& log) {
  // A mod of data only still mounts without `api` (the game warns), so it is no problem.
  if (auto api = assets::mayLeaveOutApi(pack, scripted) ? core::Result<void>{}
                                                        : assets::checkPackApi(pack.manifest);
      !api) {
    log.add(manifest, 0, 0, api.error().message);
  }
  if (pack.origin == assets::PackOrigin::Mod) {
    if (auto layer = assets::checkModLayer(pack.manifest); !layer) {
      log.add(manifest, 0, 0, layer.error().message);
    }
  }
}

void appendRules(const assets::MountedPack& pack, const std::string& manifest,
                 std::vector<PackSchemaRule>& rules) {
  for (const assets::SchemaRule& rule : pack.manifest.schemas) {
    for (const std::string& pattern : rule.ids) {
      rules.push_back({.schema = rule.schema, .pattern = pattern, .manifest = manifest});
    }
  }
}

// The pack.yaml against its schema, read through the pack's own file system, which may be an
// archive rather than the disk.
void checkManifestDocument(const assets::MountedPack& pack, const std::string& manifest,
                           SchemaCatalog& schemas, ValidationLog& log) {
  const core::JsonSchema* manifestSchema = schemas.find(ManifestSchema, manifest);
  if (manifestSchema == nullptr) {
    return;
  }
  const auto bytes = pack.fileSystem->readFile(pack.root / ManifestFile);
  if (!bytes) {
    log.add(manifest, 0, 0, std::format("cannot be read: {}", bytes.error().message));
    return;
  }
  const auto document = core::parseYaml(textOf(*bytes));
  if (!document) {
    log.add(manifest, 0, 0, document.error().message);
    return;
  }
  log.countDocument();
  for (const core::SchemaProblem& problem : manifestSchema->check(*document).problems) {
    log.add(manifest, problem.line, problem.column,
            std::format("{}: {}", problem.path, problem.message));
  }
}

// What a map art pack may hold besides the maps' pictures and models.
constexpr std::array<std::string_view, 5> StyleTexts{ManifestFile, "LICENSE", "LICENSE.md",
                                                     "README.md", "data/map_pictures.yaml"};
constexpr std::string_view MapFolder = "map/";
constexpr std::string_view BackgroundPrefix = "background_";
constexpr std::string_view LayersFile = "/layers.yaml";
constexpr std::string_view LayersFolder = "/layers/";
constexpr std::string_view ModelFile = ".glb";

// The map whose background a file of a map art pack is, or nothing for any other file.
std::optional<std::string> mapOfBackground(std::string_view file) {
  const std::size_t name = file.rfind('/') + 1;
  if (!file.starts_with(MapFolder) || !file.ends_with(".png") ||
      !file.substr(name).starts_with(BackgroundPrefix)) {
    return std::nullopt;
  }
  return std::string{file.substr(MapFolder.size(), name - 1 - MapFolder.size())};
}

// How many times larger than the map a renewed background is; nothing, with its problem told, for
// one the game would not draw.
std::optional<std::uint32_t> backgroundScale(const assets::VirtualFileSystem& stack,
                                             const assets::AssetSource& source,
                                             const assets::MapDocument& map, ValidationLog& log) {
  const std::string file = assets::pathText(source.file);
  const auto bytes = stack.read(source);
  const auto image = bytes ? assets::decodePng(*bytes) : std::unexpected{bytes.error()};
  if (!image) {
    log.add(file, 0, 0, std::format("cannot be read: {}", image.error().message));
    return std::nullopt;
  }
  const auto width = static_cast<std::uint32_t>(map.tiles.width * assets::MapTileSize);
  const auto height = static_cast<std::uint32_t>(map.tiles.height * assets::MapTileSize);
  const auto scale = assets::replacementScale(width, height, image->width, image->height);
  if (!scale) {
    log.add(file, 0, 0,
            std::format(
                "{}x{} pixels, but map {} is {}x{} (or a whole number of times it, up to {})",
                image->width, image->height, map.id, width, height, assets::MaxReplacementScale));
  }
  return scale;
}

// A renewed map is every one of its backgrounds, at one scale.
void checkRenewedMap(const assets::VirtualFileSystem& stack, const std::string& id,
                     const std::string& manifest, ValidationLog& log) {
  const auto map = assets::loadMapDocument(stack, id);
  if (!map) {
    log.add(manifest, 0, 0, std::format("map {}: {}", id, map.error().message));
    return;
  }
  std::set<std::uint32_t> scales;
  for (const assets::MapBackground& background : map->assets.backgrounds) {
    const assets::AssetSource* source = stack.styled(background.id, assets::MapArtStyle);
    if (source == nullptr) {
      log.add(manifest, 0, 0,
              std::format("map {} has no renewed {}: the game keeps the original of every one", id,
                          background.id.str()));
    } else if (const auto scale = backgroundScale(stack, *source, *map, log)) {
      scales.insert(*scale);
    }
  }
  if (scales.size() > 1) {
    log.add(manifest, 0, 0, std::format("map {}: its backgrounds have different scales", id));
  }
}

// The map whose layers a file of a map art pack lists, or nothing for any other file.
std::optional<std::string> mapOfLayers(std::string_view file) {
  if (!file.starts_with(MapFolder) || !file.ends_with(LayersFile)) {
    return std::nullopt;
  }
  file.remove_suffix(LayersFile.size());
  return std::string{file.substr(MapFolder.size())};
}

bool isLayerPicture(std::string_view file) {
  return file.starts_with(MapFolder) && file.contains(LayersFolder) &&
         (file.ends_with(".webp") || file.ends_with(".png"));
}

// What a sprite of the map does that a still picture cannot, or nothing.
std::string lifeOf(const assets::MapObjectInstance& object) {
  std::string life;
  if (object.frames.size() > 1) {
    life = std::format("{} frames", object.frames.size());
  }
  if ((object.flag & assets::MapObjectInstance::HiddenFlag) != 0) {
    life += life.empty() ? "hidden at first" : ", hidden at first";
  }
  return life;
}

// Whether a piece, a fall or a whirl stands for this sprite.
bool standsFor(const assets::MapLayers& layers, std::size_t sprite) {
  const auto goesWithIt = [sprite](const auto& shown) { return shown.tie.object == sprite; };
  return std::ranges::any_of(layers.pieces, goesWithIt) ||
         (layers.flows && std::ranges::any_of(layers.flows->list, goesWithIt));
}

// Tells which sprites of the map are no longer drawn because its layers have a cover: a door or a
// lift among them would otherwise be missed only in the game.
void tellLeftOut(const assets::MapDocument& map, const assets::MapLayers& layers,
                 const std::string& file, ValidationLog& log) {
  if (!layers.cover || !map.objects) {
    return;
  }
  std::size_t still = 0;
  std::string living;
  for (std::size_t index = 0; index < map.objects->instances.size(); ++index) {
    const assets::MapObjectInstance& object = map.objects->instances[index];
    if ((object.flag & assets::MapObjectInstance::ScreenSpaceFlag) != 0 ||
        std::ranges::contains(layers.keeps, index) || standsFor(layers, index)) {
      continue;
    }
    if (const std::string life = lifeOf(object); life.empty()) {
      ++still;
    } else {
      living += std::format("; {} at {},{} ({})", index, object.x, object.y, life);
    }
  }
  if (still > 0 || !living.empty()) {
    log.warn({.file = file,
              .message = std::format("map {}: the cover leaves out {} still sprites{}", map.id,
                                     still, living)});
  }
}

// Tells which lights the hours' pictures are without and nothing ever turns on: their night is
// dark.
void tellNeverLit(const std::string& map, const assets::MapLayers& layers, const std::string& file,
                  ValidationLog& log) {
  for (const assets::MapLampLight& light : layers.lights) {
    const bool dark = std::ranges::none_of(light.strength, [](float much) { return much > 0.0F; });
    if (light.apart && (dark || (!light.on && !light.trigger))) {
      log.warn({.file = file,
                .message = std::format(
                    "map {}: the light '{}' is apart from the pictures and is never lit", map,
                    light.id)});
    }
  }
}

void checkRenewedLayers(const assets::VirtualFileSystem& stack, const std::string& id,
                        const std::string& file, ValidationLog& log) {
  const auto map = assets::loadMapDocument(stack, id);
  if (!map) {
    log.add(file, 0, 0, std::format("the layers of no map: {}", map.error().message));
    return;
  }
  const auto layers = assets::loadMapLayers(stack, *map, assets::MapArt::Retail);
  if (!layers) {
    log.add(file, 0, 0, layers.error().message);
  } else if (*layers) {
    tellLeftOut(*map, (*layers)->layers, file, log);
    tellNeverLit(id, (*layers)->layers, file, log);
  }
}

std::size_t jointsOf(const assets::ModelData& model) {
  return model.skin ? model.skin->joints.size() : 0;
}

// A renewed model stands where the game puts its own, posed by the same joints.
void checkRenewedModel(const assets::VirtualFileSystem& stack, const assets::MountedPack& pack,
                       const std::string& path, ValidationLog& log) {
  const std::string file = assets::pathText(pack.root / path);
  const auto id = assets::assetIdOfFile(path);
  if (!id) {
    log.add(file, 0, 0, id.error().message);
    return;
  }
  const auto model = pack.fileSystem->readFile(pack.root / path).and_then([](const auto& bytes) {
    return assets::parseModel(bytes);
  });
  if (!model) {
    log.add(file, 0, 0, std::format("cannot be read: {}", model.error().message));
    return;
  }
  if (stack.resolve(*id) == nullptr) {
    log.add(file, 0, 0, std::format("the game has no model {} to draw this one for", id->str()));
    return;
  }
  if (const auto own = assets::loadModel(stack, *id); own && jointsOf(*own) != jointsOf(*model)) {
    log.warn({.file = file,
              .message = std::format("{} joints, but the game's has {}: its poses are not drawn",
                                     jointsOf(*model), jointsOf(*own))});
  }
}

// A map art pack is only what is seen: collision, exits and events stay the game's.
void checkStylePack(const assets::VirtualFileSystem& stack, const assets::MountedPack& pack,
                    const std::string& manifest, ValidationLog& log) {
  const auto files = pack.fileSystem->listFiles(pack.root);
  if (pack.manifest.style != assets::MapArtStyle || !files) {
    return;
  }
  std::set<std::string> maps;
  for (const std::string& file : *files) {
    if (auto map = mapOfBackground(file)) {
      maps.insert(std::move(*map));
    } else if (const auto layered = mapOfLayers(file)) {
      checkRenewedLayers(stack, *layered, assets::pathText(pack.root / file), log);
    } else if (file.ends_with(ModelFile)) {
      checkRenewedModel(stack, pack, file, log);
    } else if (!isLayerPicture(file) && !file.starts_with(assets::StylePreviewPrefix) &&
               !std::ranges::contains(StyleTexts, std::string_view{file})) {
      log.add(
          assets::pathText(pack.root / file), 0, 0,
          "a map art pack holds only the maps' backgrounds, their layers, models and its previews");
    }
  }
  for (const std::string& map : maps) {
    checkRenewedMap(stack, map, manifest, log);
  }
}

} // namespace

std::vector<PackSchemaRule> checkManifests(const assets::VirtualFileSystem& stack,
                                           SchemaCatalog& schemas, ValidationLog& log) {
  const std::vector<std::string> scripted = assets::packsWithLua(stack);
  std::vector<PackSchemaRule> rules;
  for (const assets::MountedPack& pack : stack.packs()) {
    const std::string manifest = assets::pathText(pack.root / ManifestFile);
    checkPackRights(pack, scripted, manifest, log);
    appendRules(pack, manifest, rules);
    checkManifestDocument(pack, manifest, schemas, log);
    checkStylePack(stack, pack, manifest, log);
  }
  return rules;
}

} // namespace dwe::dwx::validation
