#pragma once

namespace dwe::assets {

struct MapImages;
struct MapLayerImages;

// Gives layers without `hours` a whole picture per hour: the backgrounds the map is drawn with, the
// renewed ones or the game's own.
void takeGround(MapLayerImages& layers, const MapImages& images);

} // namespace dwe::assets
