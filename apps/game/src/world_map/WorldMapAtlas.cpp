#include "world_map/WorldMapAtlas.hpp"

#include <CoreLog.hpp>

#include <utility>

namespace dwe::app {

using game::world_chart::ChartLayer;

namespace {

std::vector<ChartLayer> readLayers(const assets::VirtualFileSystem& files) {
  auto layers = game::world_chart::loadChartLayers(files);
  if (!layers) {
    core::logWarning("world map: {}; the map cannot be drawn", layers.error().message);
    return {};
  }
  return std::move(*layers);
}

} // namespace

void WorldMapAtlas::prepare() {
  if (!layers_ && !reading_.started()) {
    reading_.start([files = files_] { return readLayers(*files); });
  }
}

std::span<const game::world_chart::Picture> WorldMapAtlas::pictures() {
  if (auto layers = reading_.poll()) {
    layers_ = std::move(*layers);
  }
  return layers_ && !layers_->empty() ? std::span{layers_->front().chart.pictures}
                                      : std::span<const game::world_chart::Picture>{};
}

bool WorldMapAtlas::load() {
  if (!layers_) {
    layers_ = reading_.started() ? reading_.wait() : readLayers(*files_);
  }
  return !layers_->empty();
}

bool WorldMapAtlas::open(const PackPlays& plays) {
  if (!load()) {
    return false;
  }
  std::vector<bool> playing;
  for (const ChartLayer& layer : *layers_) {
    playing.push_back(plays(layer.pack));
  }
  if (!joined_ || playing != playing_) {
    joined_ = std::make_unique<Joined>(game::world_chart::activeChart(*layers_, plays));
    playing_ = std::move(playing);
  }
  return true;
}

} // namespace dwe::app
