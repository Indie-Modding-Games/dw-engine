#include <AssetsMapPatch.hpp>
#include <ContentId.hpp>
#include <MapDocument.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <numbers>
#include <system_error>
#include <utility>

namespace dwe::assets {

namespace {

constexpr std::size_t CellCount = static_cast<std::size_t>(MapCollision::Size) * MapCollision::Size;
constexpr std::int32_t GridOrigin = MapCollision::Size / 2;

int variantOrder(std::string_view variant) {
  constexpr std::array<std::string_view, 3> Named = {"day", "dusk", "night"};
  for (std::size_t i = 0; i < Named.size(); ++i) {
    if (variant == Named.at(i)) {
      return static_cast<int>(i);
    }
  }
  int number = 0;
  constexpr std::string_view Palette = "palette";
  if (variant.starts_with(Palette)) {
    const std::string_view digits = variant.substr(Palette.size());
    std::from_chars(digits.data(), digits.data() + digits.size(), number);
  }
  return static_cast<int>(Named.size()) + number;
}

std::optional<std::int32_t> parseIndex(std::string_view text) {
  std::int32_t value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size() || text.empty()) {
    return std::nullopt;
  }
  return value;
}

} // namespace

std::size_t MapCollision::indexOf(CollisionCell cell) {
  return (static_cast<std::size_t>(cell.row) * static_cast<std::size_t>(Size)) +
         static_cast<std::size_t>(cell.column);
}

MapCollision::MapCollision() : values_(CellCount, 0) {}

std::optional<MapCollision> MapCollision::fromValues(std::vector<std::uint8_t> values) {
  if (values.size() != CellCount) {
    return std::nullopt;
  }
  return MapCollision{std::move(values)};
}

bool MapCollision::contains(CollisionCell cell) {
  return cell.column >= 0 && cell.column < Size && cell.row >= 0 && cell.row < Size;
}

std::uint8_t MapCollision::value(CollisionCell cell) const {
  if (!contains(cell)) {
    return BlockedBit;
  }
  return values_[indexOf(cell)];
}

CollisionKind MapCollision::kind(CollisionCell cell) const {
  const std::uint8_t raw = value(cell);
  if (raw == 0) {
    return CollisionKind::Free;
  }
  if ((raw & BlockedBit) != 0) {
    return CollisionKind::Blocked;
  }
  return CollisionKind::Trigger;
}

std::optional<std::uint8_t> MapCollision::trigger(CollisionCell cell) const {
  if (kind(cell) != CollisionKind::Trigger) {
    return std::nullopt;
  }
  return value(cell);
}

void MapCollision::setValue(CollisionCell cell, std::uint8_t value) {
  if (contains(cell)) {
    values_[indexOf(cell)] = value;
  }
}

const AssetId* MapAssetIds::background(std::string_view variant) const {
  const auto found = std::ranges::find(backgrounds, variant, &MapBackground::variant);
  return found == backgrounds.end() ? nullptr : &found->id;
}

const MapWarp* MapDocument::warp(std::int32_t exit) const {
  const auto found = std::ranges::find(warps, exit, &MapWarp::exit);
  return found == warps.end() ? nullptr : &*found;
}

const MapExitPatch* MapDocument::exitPatch(std::int32_t exit) const {
  const auto found = std::ranges::find(patchedExits, exit, &MapExitPatch::exit);
  return found == patchedExits.end() ? nullptr : &*found;
}

core::Result<AssetId> mapDataId(std::string_view mapId) {
  return AssetId::parse(std::format("map/{}/data", contentAssetPath(mapId)));
}

std::string_view mapAssetsOf(const MapDocument& document) {
  return document.assetsFrom.empty() ? std::string_view{document.id}
                                     : std::string_view{document.assetsFrom};
}

MapAssetIds findMapAssets(const VirtualFileSystem& vfs, std::string_view mapId) {
  const std::string prefix = std::format("map/{}/", contentAssetPath(mapId));
  constexpr std::string_view BackgroundPrefix = "background_";
  constexpr std::string_view MetaSuffix = "_meta";
  constexpr std::array<std::pair<std::string_view, std::int32_t>, 2> TextureFolders = {{
      {"texture8/", 8},
      {"texture4/", 4},
  }};

  MapAssetIds assets;
  std::vector<AssetId> metas;
  for (const AssetId& id : vfs.ids()) {
    const std::string_view text = id.str();
    if (!text.starts_with(prefix)) {
      continue;
    }
    const std::string_view name = text.substr(prefix.size());
    if (name.starts_with(BackgroundPrefix) && !name.contains('/')) {
      assets.backgrounds.push_back(
          {.variant = std::string{name.substr(BackgroundPrefix.size())}, .id = id});
      continue;
    }
    for (const auto& [folder, bits] : TextureFolders) {
      if (!name.starts_with(folder)) {
        continue;
      }
      const std::string_view file = name.substr(folder.size());
      if (file.ends_with(MetaSuffix)) {
        metas.push_back(id);
      } else if (const auto index = parseIndex(file)) {
        assets.textures.push_back(
            {.bitsPerPixel = bits, .index = *index, .image = id, .meta = std::nullopt});
      }
    }
  }
  for (MapTexture& texture : assets.textures) {
    const std::string metaText = texture.image.str() + std::string{MetaSuffix};
    const auto meta = std::ranges::find(metas, metaText, &AssetId::str);
    if (meta != metas.end()) {
      texture.meta = *meta;
    }
  }
  std::ranges::sort(assets.backgrounds, {},
                    [](const MapBackground& b) { return variantOrder(b.variant); });
  std::ranges::sort(assets.textures, [](const MapTexture& a, const MapTexture& b) {
    return a.bitsPerPixel != b.bitsPerPixel ? a.bitsPerPixel > b.bitsPerPixel : a.index < b.index;
  });
  return assets;
}

core::Result<MapDocument> loadMapDocument(const VirtualFileSystem& vfs, std::string_view mapId) {
  return loadMapDocument(vfs, mapId, {});
}

core::Result<MapDocument> loadMapDocument(const VirtualFileSystem& vfs, std::string_view mapId,
                                          std::span<const MapPatchText> extra) {
  auto id = mapDataId(mapId);
  if (!id) {
    return std::unexpected{core::Error{std::format("map '{}': {}", mapId, id.error().message)}};
  }
  auto bytes = vfs.read(*id);
  if (!bytes) {
    return std::unexpected{core::Error{std::format("map '{}': {}", mapId, bytes.error().message)}};
  }
  const std::string_view text{reinterpret_cast<const char*>(bytes->data()), bytes->size()};
  auto patches = readMapPatches(vfs, mapId);
  if (!patches) {
    return std::unexpected{
        core::Error{std::format("map '{}': {}", mapId, patches.error().message)}};
  }
  patches->insert(patches->end(), extra.begin(), extra.end());
  auto document = patches->empty() ? parseMapDocument(text) : patchMapDocument(text, *patches);
  if (!document) {
    return std::unexpected{
        core::Error{std::format("map '{}': {}", mapId, document.error().message)}};
  }
  document->id = std::string{mapId};
  document->assets = findMapAssets(vfs, mapAssetsOf(*document));
  return document;
}

glm::vec3 toWorldPosition(glm::ivec3 original) {
  return core::fromOriginalAxes(glm::vec3{original});
}

// map_collision.c: getModelTile, with floor instead of its truncation toward zero.
CollisionCell collisionCellAt(glm::vec3 world) {
  return {.column = static_cast<std::int32_t>(std::floor(world.x / CollisionCellSize)) + GridOrigin,
          .row = static_cast<std::int32_t>(std::floor(world.z / CollisionCellSize)) + GridOrigin};
}

CollisionCell originalCellAt(glm::vec3 world) {
  // The original's whole units: a world position is the nearest one, as a float a hair off a whole
  // unit stands for it (a walk that glides along x -400 can sit at -399.99, the next cell over).
  const auto x = static_cast<std::int32_t>(std::lround(world.x));
  const auto z = static_cast<std::int32_t>(std::lround(-world.z));
  const auto size = static_cast<std::int32_t>(CollisionCellSize);
  return {.column = (x / size) + GridOrigin - (x < 0 ? 1 : 0),
          .row = GridOrigin - (z / size) - (z > 0 ? 1 : 0)};
}

glm::vec3 collisionCellMin(CollisionCell cell) {
  return {static_cast<float>(cell.column - GridOrigin) * CollisionCellSize, 0.0F,
          static_cast<float>(cell.row - GridOrigin) * CollisionCellSize};
}

glm::vec3 collisionCellCenter(CollisionCell cell) {
  return collisionCellMin(cell) +
         glm::vec3{CollisionCellSize / 2.0F, 0.0F, CollisionCellSize / 2.0F};
}

float yawFromOriginal(std::int32_t rotation) {
  return -static_cast<float>(rotation) * 2.0F * std::numbers::pi_v<float> /
         static_cast<float>(core::OriginalAnglePerTurn);
}

std::int32_t yawToOriginal(float yaw) {
  const float turns = -yaw / (2.0F * std::numbers::pi_v<float>);
  const auto rotation = static_cast<std::int32_t>(
      std::lround(turns * static_cast<float>(core::OriginalAnglePerTurn)));
  return ((rotation % core::OriginalAnglePerTurn) + core::OriginalAnglePerTurn) %
         core::OriginalAnglePerTurn;
}

glm::vec3 forwardOfYaw(float yaw) {
  return {std::sin(yaw), 0.0F, std::cos(yaw)};
}

float yawOfDirection(glm::vec3 direction) {
  if (direction.x == 0.0F && direction.z == 0.0F) {
    return 0.0F;
  }
  return std::atan2(direction.x, direction.z);
}

SpawnPoint warpSpawn(const MapWarp& warp) {
  return {.position = toWorldPosition(warp.spawn), .yaw = yawFromOriginal(warp.rotation)};
}

} // namespace dwe::assets
