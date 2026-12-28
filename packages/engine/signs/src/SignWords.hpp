#pragma once

#include <AssetsImage.hpp>
#include <CoreMath.hpp>
#include <IndexedImage.hpp>
#include <MapLayerImages.hpp>
#include <SignOverlay.hpp>
#include <SignsSignPainter.hpp>

#include <cstdint>
#include <span>
#include <string_view>

// The words of a renewed map: its pictures leave the boards blank, and the signs of its own overlay
// are drawn on a sheet that lies over them (docs/modules/engine/signs.md).
namespace dwe::signs {

// The name of the sheet among the map's pictures; no file can have it.
inline constexpr std::string_view WordsPicture = "signs/words";

// What the words are written on: the picture of the day and how it lies.
struct WordsGround {
  assets::Image day;
  // Its pixels per background pixel, and those the sheet gets.
  float dayScale = 1.0F;
  std::uint32_t scale = 1;
};

// The colour the picture has at a point of the map, in background pixels.
assets::PaletteColor dayColorAt(const WordsGround& ground, glm::vec2 point);

WordsGround wordsGroundOf(const assets::MapLayerImages& layers);

// The signs drawn on one sheet, one under another in their order: its size depends on their regions
// alone, never on the texts. Nothing for no signs.
assets::Image paintWords(std::span<const Sign> signs, const SignResources& resources,
                         const WordsGround& ground);

// Adds the sheet to the map's pictures and a piece for each sign, or for each sprite it shows with.
void addWords(assets::MapLayerImages& layers, std::span<const Sign> signs, assets::Image sheet);

} // namespace dwe::signs
