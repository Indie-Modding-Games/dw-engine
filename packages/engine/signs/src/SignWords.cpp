#include <SignWords.hpp>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "painter/Canvas.hpp"
#include "painter/Paint.hpp"

namespace dwe::signs {

assets::PaletteColor dayColorAt(const WordsGround& ground, glm::vec2 point) {
  const glm::vec2 last{ground.day.width - 1, ground.day.height - 1};
  const glm::uvec2 at{glm::clamp(point * ground.dayScale, glm::vec2{0.0F}, last)};
  const std::size_t slot = ((static_cast<std::size_t>(at.y) * ground.day.width) + at.x) * 4;
  const auto channel = [&](std::size_t index) {
    return std::to_integer<std::uint8_t>(ground.day.pixels[slot + index]);
  };
  return {.red = channel(0), .green = channel(1), .blue = channel(2), .alpha = 255};
}

WordsGround wordsGroundOf(const assets::MapLayerImages& layers) {
  const auto& day = layers.layers.hours[assets::DayHour];
  const assets::Image* picture = day ? layers.find(day->picture) : nullptr;
  if (picture == nullptr) {
    return {.day = {}, .scale = layers.scale};
  }
  return {.day = *picture,
          .dayScale = static_cast<float>(picture->width) / layers.mapSize.x,
          .scale = layers.scale};
}

assets::Image paintWords(std::span<const Sign> signs, const SignResources& resources,
                         const WordsGround& ground) {
  const auto scale = static_cast<std::int32_t>(ground.scale);
  assets::Image sheet;
  for (const Sign& sign : signs) {
    sheet.width = std::max(sheet.width, static_cast<std::uint32_t>(sign.region.width * scale));
    sheet.height += static_cast<std::uint32_t>(sign.region.height * scale);
  }
  sheet.pixels.resize(static_cast<std::size_t>(sheet.width) * sheet.height * 4);
  const std::vector<SignTextLayout> layouts = layOutSigns(signs, resources);
  painter::WordPlace place{.scale = scale};
  for (std::size_t index = 0; index < signs.size(); ++index) {
    const Sign& sign = signs[index];
    place.shows = nullptr;
    if (sign.style.on && ground.day.width > 0) {
      place.shows = [&](const PixelPoint& point) {
        return painter::distance(painter::colorOf(dayColorAt(ground, {point.x, point.y})),
                                 painter::colorOf(sign.style.on->color)) <=
               sign.style.on->tolerance;
      };
    }
    if (const SignFont* font = resources.font(sign.font)) {
      painter::paintWord(sheet, place, sign, layouts[index], *font);
    }
    place.top += sign.region.height * scale;
  }
  return sheet;
}

void addWords(assets::MapLayerImages& layers, std::span<const Sign> signs, assets::Image sheet) {
  layers.pictures.emplace_back(WordsPicture, std::move(sheet));
  std::int32_t top = 0;
  for (const Sign& sign : signs) {
    assets::MapPiece piece{.picture = {std::string{WordsPicture}, {}, {}},
                           .position = {sign.region.x, sign.region.y},
                           .size = {sign.region.width, sign.region.height},
                           .from = glm::vec2{0, top},
                           .glow = sign.style.lit};
    if (sign.target.objects.empty()) {
      layers.layers.pieces.push_back(piece);
    }
    for (const std::int32_t object : sign.target.objects) {
      piece.tie.object = static_cast<std::size_t>(object);
      layers.layers.pieces.push_back(piece);
    }
    top += sign.region.height;
  }
}

} // namespace dwe::signs
