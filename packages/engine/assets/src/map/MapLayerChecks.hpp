#pragma once

#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <CoreMath.hpp>

#include <cstdint>
#include <optional>

namespace dwe::assets {

struct MapDocument;
struct MapLayers;

// How many times a picture is as large as the map, when it is a whole number.
[[nodiscard]] std::optional<std::uint32_t> timesTheMap(const Image& image, glm::vec2 map);

[[nodiscard]] bool sameShape(const Image& image, glm::vec2 map);

// Whether the map has every object the layers name.
core::Result<void> checkObjects(const MapLayers& layers, const MapDocument& document);

} // namespace dwe::assets
