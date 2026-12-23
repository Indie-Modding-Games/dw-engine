#include "world_map/WorldMapMist.hpp"

#include <CoreLog.hpp>

#include <utility>

namespace dwe::app {

WorldMapMist::~WorldMapMist() {
  drop();
}

void WorldMapMist::drop() {
  if (texture_) {
    renderer_->destroyTexture(*texture_);
    texture_.reset();
  }
}

WorldMapMist::Mask WorldMapMist::maskOf(const game::world_chart::FogMask& fog) {
  Mask mask{.box = fog.box, .size = {fog.width, fog.height}, .pixels = {}};
  mask.pixels.reserve(fog.cover.size() * 4);
  for (const std::uint8_t value : fog.cover) {
    mask.pixels.insert(mask.pixels.end(), 4, std::byte{value});
  }
  return mask;
}

void WorldMapMist::cover(const game::world_chart::Visit& visit) {
  drop();
  game::world_chart::WorldChart ground;
  ground.zones = visit.chart->zones;
  coming_.start([ground = std::move(ground), known = visit.known] {
    return maskOf(game::world_chart::fogOver(ground, known));
  });
}

void WorldMapMist::update() {
  const auto mask = coming_.poll();
  if (!mask || mask->pixels.empty()) {
    return;
  }
  box_ = mask->box;
  if (auto texture =
          renderer_->queueTexture({.width = mask->size.x, .height = mask->size.y}, mask->pixels)) {
    texture_ = *texture;
  } else {
    core::logWarning("world map: the mist: {}", texture.error().message);
  }
}

std::optional<std::uint32_t> WorldMapMist::texture() const {
  return texture_ ? std::optional{texture_->index} : std::nullopt;
}

} // namespace dwe::app
