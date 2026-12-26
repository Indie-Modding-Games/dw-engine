#pragma once

#include <AssetsImage.hpp>
#include <MapLayerImages.hpp>
#include <MapLayers.hpp>

#include <array>
#include <string_view>

namespace dwe::render {

// The name a map's have among its pictures; no file of a pack has a blank in its name.
inline constexpr std::string_view LampMomentsName = "lamp moments";

// When in the evening each lamp is lit, 0 to 1, a channel for each group of lamps: the small bright
// spots of a group's picture are its lamps, each with a moment of its own, and all the rest goes
// with the nearest. The same pictures give the same moments on every machine.
[[nodiscard]] assets::Image
lampMoments(const std::array<const assets::Image*, assets::MaxLampLights>& groups);

// Adds those of its lamps to a map's pictures, if it has any.
void addLampMoments(assets::MapLayerImages& images);

} // namespace dwe::render
