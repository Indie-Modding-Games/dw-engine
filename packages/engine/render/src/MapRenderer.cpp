#include <CoreLog.hpp>
#include <MapRenderer.hpp>

#include <map/MapParts.hpp>

#include <array>
#include <format>
#include <utility>

namespace dwe::render {

core::Result<std::unique_ptr<MapRenderer>> MapRenderer::create(Renderer& renderer) {
  auto pipelines = MapPipelines::create(renderer);
  if (!pipelines) {
    return std::unexpected{pipelines.error()};
  }
  const std::array<std::byte, 4> blackPixel{std::byte{0}, std::byte{0}, std::byte{0},
                                            std::byte{255}};
  auto black = renderer.createTexture({.width = 1, .height = 1}, blackPixel);
  if (!black) {
    return std::unexpected{black.error()};
  }
  return std::unique_ptr<MapRenderer>{
      new MapRenderer{std::make_unique<MapParts>(renderer, std::move(*pipelines), *black)}};
}

MapRenderer::MapRenderer(std::unique_ptr<MapParts> parts) : parts_(std::move(parts)) {}

MapRenderer::~MapRenderer() {
  releaseMap();
  parts_->hdTarget.release();
  parts_->billboards.release();
  parts_->kit.renderer.destroyTexture(parts_->kit.black);
}

void MapRenderer::releaseMap() {
  parts_->hd.release();
  parts_->content.release();
  parts_->colors.release();
  parts_->view.reset(MapCameraDesc{});
  parts_->layers = {};
}

core::Result<void> MapRenderer::setMap(const MapSceneData& scene, std::size_t variant) {
  releaseMap();
  const assets::MapImages& images = scene.images;
  if (images.backgroundPalettes.empty()) {
    return core::fail(std::format("map {} has no background palette", scene.document.id));
  }
  MapParts& parts = *parts_;
  auto loaded = parts.content.loadBackground(images.background, scene.camera.backgroundSize)
                    .and_then([&] { return parts.colors.load(images.backgroundPalettes, variant); })
                    .and_then([&] { return parts.content.loadSprites(images); });
  if (!loaded) {
    releaseMap();
    return loaded;
  }
  parts.view.reset(scene.camera);
  if (scene.document.objects) {
    parts.layers = MapDepthLayers{*scene.document.objects, parts.view.mapCamera()};
  }
  parts.hd.load(images);
  return {};
}

bool MapRenderer::updateImages(const assets::MapImages& images) {
  if (!hasMap() || images.sprites.textures.size() != parts_->content.sprites().size()) {
    core::logWarning("map: the images to update do not match the map shown");
    return false;
  }
  const bool ok = parts_->content.update(images);
  parts_->hd.imagesChanged();
  return ok;
}

void MapRenderer::update(double animationSeconds, double fadeSeconds, glm::vec3 worldFocus) {
  parts_->view.follow(worldFocus);
  if (!hasMap()) {
    return;
  }
  parts_->layers.update(animationSeconds);
  parts_->colors.advance(fadeSeconds);
}

bool MapRenderer::hasMap() const {
  return parts_->content.loaded();
}

const MapCamera& MapRenderer::camera() const {
  return parts_->view.camera();
}

const MapCamera& MapRenderer::mapCamera() const {
  return parts_->view.mapCamera();
}

MapView& MapRenderer::view() {
  return parts_->view;
}

MapColors& MapRenderer::colors() {
  return parts_->colors;
}

MapBillboards& MapRenderer::billboards() {
  return parts_->billboards;
}

MapHdScenery& MapRenderer::scenery() {
  return parts_->scenery;
}

MapDepthLayers& MapRenderer::layers() {
  return parts_->layers;
}

Drawer& MapRenderer::backgroundDrawer() {
  return parts_->background;
}

Drawer& MapRenderer::groundDrawer() {
  return parts_->ground;
}

Drawer& MapRenderer::layerDrawer() {
  return parts_->foreground;
}

} // namespace dwe::render
