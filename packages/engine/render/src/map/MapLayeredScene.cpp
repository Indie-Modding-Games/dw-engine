#include <map/MapLayeredScene.hpp>

#include <string>

namespace dwe::render {

core::Result<void> MapLayeredScene::load(const assets::MapLayerImages& images,
                                         const MapWaterShore& shore, const MapCamera& camera) {
  textures.take(*coming);
  if (auto uploaded = textures.load(images); !uploaded) {
    return uploaded;
  }
  const assets::MapLayers& layers = images.layers;
  mapSize = images.mapSize;
  light.release();
  light.load(layers, textures);
  if (layers.cover) {
    const std::string& name = layers.cover->picture;
    cover.load(*layers.cover, *images.find(name), textures.find(name), mapSize);
  }
  pieces.load(layers.pieces, textures, camera, static_cast<float>(images.scale));
  far.load(layers.far, textures, images);
  front.load(layers.front, textures, images);
  points.load(layers.points);
  grit.load(images, camera);
  clouds.load(images, textures);
  current.load(images, textures);
  water.load(images, shore, textures, camera);
  flows.load(images, textures);
  falls.load(images, textures, camera);
  loaded = true;
  return {};
}

void MapLayeredScene::release() {
  textures.release();
  light.release();
  cover.release();
  pieces.release();
  far.release();
  front.release();
  points.release();
  grit.release();
  current.release();
  water.release();
  flows.release();
  falls.release();
  loaded = false;
}

} // namespace dwe::render
