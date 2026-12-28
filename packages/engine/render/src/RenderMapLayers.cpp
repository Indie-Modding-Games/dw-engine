#include <MapCamera.hpp>
#include <RenderMapLayers.hpp>

#include <algorithm>
#include <numeric>
#include <utility>

namespace dwe::render {

static_assert(OrderingTableStep == assets::MapOrderingTableStep);

std::int32_t mapSpriteOrderValue(const assets::MapSprite& sprite, const MapCamera& camera) {
  return assets::mapSpriteOrderValue(
      sprite, camera.viewDepth(core::fromOriginalAxes(glm::vec3{sprite.position})));
}

MapDepthLayers::MapDepthLayers(const assets::MapObjects& objects, const MapCamera& camera)
    : sprites_(objects.sprites) {
  std::vector<MapLayerInstance>& placed = instances();
  placed.reserve(objects.instances.size());
  for (const assets::MapObjectInstance& source : objects.instances) {
    MapLayerInstance instance{
        .frames = source.frames,
        .position = {static_cast<float>(source.x), static_cast<float>(source.y)},
        .rest = {static_cast<float>(source.x), static_cast<float>(source.y)},
        .orderValue = assets::MapOrder::Farthest,
        .hidden = source.flag == assets::MapObjectInstance::HiddenFlag,
        .screenSpace = (source.flag & assets::MapObjectInstance::ScreenSpaceFlag) != 0,
        .frame = 0,
        .timer = 0,
    };
    // The depth comes from the first sprite of the animation that is not blank.
    const auto first =
        std::ranges::find_if(instance.frames, [this](const assets::MapSpriteFrame& frame) {
          return frame.sprite >= 0 && std::cmp_less(frame.sprite, sprites_.size());
        });
    if (first != instance.frames.end()) {
      instance.orderValue =
          mapSpriteOrderValue(sprites_[static_cast<std::size_t>(first->sprite)], camera);
    }
    if (instance.screenSpace) {
      instance.orderValue = assets::MapOrder::ScreenSpace;
    }
    placed.push_back(std::move(instance));
  }
  sortDrawOrder();
  quads_.reserve(instances().size());
}

void MapDepthLayers::sortDrawOrder() {
  // Far to near. In one ordering-table entry the original draws the instance added last first
  // (AddPrim prepends).
  drawOrder_.resize(instances().size());
  // NOLINTNEXTLINE(modernize-use-ranges): NDK r29's libc++ has no std::ranges::iota.
  std::iota(drawOrder_.begin(), drawOrder_.end(), std::size_t{0});
  std::ranges::sort(drawOrder_, [this](std::size_t lhs, std::size_t rhs) {
    if (instances()[lhs].orderValue != instances()[rhs].orderValue) {
      return instances()[lhs].orderValue > instances()[rhs].orderValue;
    }
    return lhs > rhs;
  });
  if (kept_) {
    std::erase_if(drawOrder_, [this](std::size_t instance) {
      return !std::ranges::contains(*kept_, instance);
    });
  }
}

void MapDepthLayers::keepOnly(std::vector<std::size_t> kept) {
  kept_ = std::move(kept);
  sortDrawOrder();
}

void MapDepthLayers::setOrderValue(std::size_t instance, std::int32_t value) {
  if (instance < instances().size() && instances()[instance].orderValue != value) {
    instances()[instance].orderValue = value;
    sortDrawOrder();
  }
}

void MapDepthLayers::update(double seconds) {
  pendingSeconds_ += seconds;
  constexpr double FrameSeconds = 1.0 / FramesPerSecond;
  while (pendingSeconds_ >= FrameSeconds) {
    pendingSeconds_ -= FrameSeconds;
    tick();
  }
}

void MapDepthLayers::tick() {
  for (MapLayerInstance& instance : instances()) {
    // A broken one stays as it was when it broke.
    if (instance.frames.empty() || !instance.parts.empty()) {
      continue;
    }
    // renderMapOverlays counts frames for hidden instances too, and only moves on when the timer
    // reaches the frame's time exactly.
    ++instance.timer;
    if (instance.timer == instance.frames[instance.frame].time) {
      instance.timer = 0;
      instance.frame = (instance.frame + 1) % instance.frames.size();
    }
  }
}

const std::vector<DepthLayerQuad>& MapDepthLayers::quads() {
  quads_.clear();
  for (const std::size_t index : drawOrder_) {
    const MapLayerInstance& instance = instances()[index];
    if (instance.hidden || instance.stoodIn || instance.screenSpace || instance.frames.empty()) {
      continue;
    }
    const std::int32_t sprite = instance.frames[instance.frame].sprite;
    if (sprite < 0 || std::cmp_greater_equal(sprite, sprites_.size())) {
      continue;
    }
    const assets::MapSprite& definition = sprites_[static_cast<std::size_t>(sprite)];
    const DepthLayerQuad whole{
        .instance = index,
        .sprite = static_cast<std::size_t>(sprite),
        .position = instance.position + instance.offset,
        .size = {static_cast<float>(definition.width), static_cast<float>(definition.height)},
        .viewDepth = mapSpriteDepth(instance.orderValue),
        .blend = assets::spriteBlend(definition.transparency),
        .lying = instance.lying,
    };
    if (instance.parts.empty()) {
      quads_.push_back(whole);
      continue;
    }
    for (const MapLayerPart& part : instance.parts) {
      for (const PixelRect& row : part.rows) {
        DepthLayerQuad& quad = quads_.emplace_back(whole);
        quad.position += row.origin;
        quad.size = row.size;
        quad.texel = row.origin;
        quad.part = &part;
      }
    }
  }
  return quads_;
}

std::int32_t MapDepthLayers::orderValue(std::size_t instance) const {
  return instance < instances().size() ? instances()[instance].orderValue
                                       : assets::MapOrder::Farthest;
}

std::optional<glm::vec2> MapDepthLayers::spriteSize(std::size_t instance) const {
  if (instance >= instances().size()) {
    return std::nullopt;
  }
  for (const assets::MapSpriteFrame& frame : instances()[instance].frames) {
    if (frame.sprite != assets::MapSpriteFrame::BlankSprite && frame.sprite >= 0 &&
        static_cast<std::size_t>(frame.sprite) < sprites_.size()) {
      const assets::MapSprite& sprite = sprites_[static_cast<std::size_t>(frame.sprite)];
      return glm::vec2{static_cast<float>(sprite.width), static_cast<float>(sprite.height)};
    }
  }
  return std::nullopt;
}

void MapDepthLayers::restartAnimation(std::size_t instance) {
  if (instance < instances().size()) {
    instances()[instance].frame = 0;
    instances()[instance].timer = 0;
    pendingSeconds_ = 0.0;
  }
}

} // namespace dwe::render
