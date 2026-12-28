#include "sprites/ItemSprites.hpp"

#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <ImageReference.hpp>
#include <MapImages.hpp>
#include <MapRenderer.hpp>
#include <RenderGroundShadows.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "actors/ActorPoses.hpp"
#include "battle/BattleVisualModels.hpp"
#include "battle/StatusBillboards.hpp"
#include "battle/TechniqueEffects.hpp"
#include "light/ShadowSpot.hpp"
#include "scene/FieldCore.hpp"
#include "scene/TextureImages.hpp"

namespace dwe::app {

namespace {

// The items' icons: ETCDAT/ITEM.TIM, a 16 x 16 cell per item number in rows of 16, drawn with the
// item's palette (utils2.c: setItemTexture). The last column and row are 15 texels.
constexpr std::string_view ItemImage = "texture/etcdat/item";
constexpr std::int32_t IconSide = 16;
constexpr std::int32_t IconsPerRow = 16;
// item.c: renderOverworldItem: a square facing the camera, centred on the item, of
// (VIEWPORT_DISTANCE << 7) / (otz * 4) pixels where otz is the depth / 4: 128 units in the world.
constexpr float IconWorldSide = 128.0F;
// item.c: renderDroppedItemShadow: a 200 x 200 quad on the ground (y 0) under the item, from
// ETCDAT/SPOT256.TIM (tpage 832, 256; uv 0x40, 0x80, 63 x 63), semi-transparent with mode 2
// (subtract) and colour 0x30, behind everything (ordering table 0xFFD).
constexpr std::string_view ShadowImage = "texture/etcdat/spot256";
constexpr float ShadowWorldSide = 200.0F;
constexpr float ShadowShade = 0x30 / 128.0F;
// The image's pixels for a billboard: the items' image with a palette, or the shadow's. The
// shadow's prim is semi-transparent and every colour of its palette has STP, so its drawn texels
// all mix.
core::Result<assets::Image> groundItemImage(const assets::VirtualFileSystem& files,
                                            std::optional<std::uint8_t> palette) {
  const std::string source =
      palette ? std::format("{}?palette={}", ItemImage, *palette) : std::string{ShadowImage};
  auto reference = ui::parseImageReference(source);
  if (!reference) {
    return std::unexpected{reference.error()};
  }
  auto image = ui::loadImage(files, *reference);
  if (!image || palette) {
    return image;
  }
  setDrawnAlpha(*image, std::byte{assets::SemiTransparentAlpha});
  return image;
}

} // namespace

void ItemSprites::setFlyingItem(std::optional<FlyingItemSprite> item) {
  setFlyingItems(item ? std::vector{*item} : std::vector<FlyingItemSprite>{});
}

void ItemSprites::setFlyingItems(std::vector<FlyingItemSprite> items) {
  const bool glides = core_.field->actors().timing().smoothMotion();
  std::erase_if(state_.flyingGlides, [&](const auto& glide) {
    return !glides || !std::ranges::contains(items, glide.first, &FlyingItemSprite::key);
  });
  if (glides) {
    for (const FlyingItemSprite& item : items) {
      state_.flyingGlides[item.key].moveTo({.position = item.position, .yaw = 0.0F});
    }
  }
  state_.flyingItems = std::move(items);
}

void ItemSprites::drawGroundItems() {
  std::vector<render::MapBillboard> billboards;
  // The shadows first: the original draws them behind everything.
  for (const GroundItemSprite& item : state_.groundItems) {
    if (const std::optional<std::size_t> shadow = groundItemTexture(std::nullopt)) {
      const render::MapBillboard spot{.centre = {item.position.x, 0.0F, item.position.z},
                                      .size = glm::vec2{ShadowWorldSide},
                                      .flat = true,
                                      .texture = *shadow,
                                      .texel = ShadowTexel,
                                      .texels = ShadowTexels,
                                      .blend = assets::SpriteBlend::Subtract,
                                      .color = glm::vec3{ShadowShade}};
      billboards.push_back(core_.map.images.finished ? render::shadowOnPicture(spot) : spot);
    }
  }
  const std::optional<std::size_t> drawn = drawnTexture();
  const auto addIcon = [&](glm::vec3 centre, std::int32_t number, std::uint8_t palette) {
    const std::optional<std::size_t> icon = drawn ? drawn : groundItemTexture(palette);
    if (!icon) {
      return;
    }
    const std::int32_t side = drawn ? state_.drawings->side : IconSide;
    const glm::ivec2 cell{number % IconsPerRow, number / IconsPerRow};
    const auto texels = [&](std::int32_t place) {
      return !drawn && place == IconsPerRow - 1 ? side - 1 : side;
    };
    billboards.push_back({.centre = centre,
                          .size = glm::vec2{IconWorldSide},
                          .flat = false,
                          .texture = *icon,
                          .texel = glm::vec2{cell * side},
                          .texels = glm::vec2{glm::ivec2{texels(cell.x), texels(cell.y)}},
                          .blend = assets::SpriteBlend::Opaque,
                          .color = glm::vec3{1.0F}});
  };
  for (const GroundItemSprite& item : state_.groundItems) {
    addIcon(item.position, item.icon, item.palette);
  }
  // game_menu.c: renderFeedingItem: the item at the player's node, through renderOverworldItem.
  if (state_.heldItem) {
    if (const std::optional<glm::vec3> hand =
            actorPoses_.playerNodePoint(state_.heldItem->node, glm::vec3{0.0F})) {
      addIcon(*hand, state_.heldItem->icon, state_.heldItem->palette);
    }
  }
  // main.c: renderThrownItem: the thrown item through renderOverworldItem.
  const bool glides = core_.frame.drawAhead && core_.field->actors().timing().smoothMotion();
  for (const FlyingItemSprite& item : state_.flyingItems) {
    const auto glide = state_.flyingGlides.find(item.key);
    addIcon(glides && glide != state_.flyingGlides.end() && glide->second.started()
                ? glide->second.drawn(*core_.frame.drawAhead).position
                : item.position,
            item.icon, item.palette);
  }
  techniqueEffects_.addEffectBillboards(billboards);
  statusBillboards_.addStatusBillboards(billboards);
  battleVisualModels_.addBattleVisualBillboards(billboards);
  statusBillboards_.addFlatFighterBillboards(billboards);
  core_.mapRenderer->billboards().set(billboards);
}

std::optional<std::size_t> ItemSprites::drawnTexture() {
  if (!state_.drawings) {
    return std::nullopt;
  }
  const std::string_view image = state_.drawings->image;
  if (const auto found = state_.drawnTextures.find(image); found != state_.drawnTextures.end()) {
    return found->second;
  }
  const auto added = addBillboard(
      *core_.mapRenderer,
      ui::parseImageReference(image).and_then([&](const ui::ImageReference& reference) {
        return ui::loadImage(*core_.files, reference);
      }));
  const std::optional<std::size_t> texture = added ? std::optional{*added} : std::nullopt;
  if (!added) {
    core::logWarning("field: no drawn items {}: {}", image, added.error().message);
  }
  state_.drawnTextures.emplace(image, texture);
  return texture;
}

std::optional<std::size_t> ItemSprites::groundItemTexture(std::optional<std::uint8_t> palette) {
  if (const auto found = state_.groundItemTextures.find(palette);
      found != state_.groundItemTextures.end()) {
    return found->second;
  }
  const auto added = addBillboard(*core_.mapRenderer, groundItemImage(*core_.files, palette));
  const std::optional<std::size_t> texture = added ? std::optional{*added} : std::nullopt;
  if (!added) {
    core::logWarning("field: no ground item image for palette {}: {}",
                     palette ? std::to_string(*palette) : std::string{"of the shadow"},
                     added.error().message);
  }
  state_.groundItemTextures.emplace(palette, texture);
  return texture;
}

} // namespace dwe::app
