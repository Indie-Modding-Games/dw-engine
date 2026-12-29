#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayerImages.hpp>
#include <MapLayeredTextures.hpp>
#include <MapLiving.hpp>
#include <Renderer.hpp>

#include <map/CloudShadows.hpp>
#include <map/MapHaze.hpp>
#include <map/MapLayeredCover.hpp>
#include <map/MapLayeredCurrent.hpp>
#include <map/MapLayeredFalls.hpp>
#include <map/MapLayeredFlows.hpp>
#include <map/MapLayeredGrit.hpp>
#include <map/MapLayeredLight.hpp>
#include <map/MapLayeredPieces.hpp>
#include <map/MapLayeredPlanes.hpp>
#include <map/MapLayeredPoints.hpp>
#include <map/MapLayeredWater.hpp>

namespace dwe::render {

// What a map in layers is made of, uploaded.
struct MapLayeredScene {
  // `living` outlives it.
  MapLayeredScene(Renderer& renderer, MapLiving& living)
      : coming(&living.coming), textures(renderer), water(living.waves) {}

  // Takes the pictures that are up already (MapLiving::coming).
  core::Result<void> load(const assets::MapLayerImages& images, const MapWaterShore& shore,
                          const MapCamera& camera);
  void release();

  MapLayeredTextures* coming;
  MapLayeredTextures textures;
  MapLayeredLight light;
  MapLayeredCover cover;
  MapLayeredPieces pieces;
  MapLayeredPlanes far;
  MapLayeredPlanes front;
  MapLayeredPoints points;
  MapLayeredGrit grit;
  CloudShadows clouds;
  MapHaze haze;
  MapLayeredCurrent current;
  MapLayeredWater water;
  MapLayeredFlows flows;
  MapLayeredFalls falls;
  glm::vec2 mapSize{1.0F};
  bool loaded = false;
};

} // namespace dwe::render
