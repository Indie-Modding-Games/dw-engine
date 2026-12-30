#include <MapGroundLight.hpp>
#include <MapImages.hpp>
#include <MapLayerImages.hpp>

#include <map/LampMoments.hpp>
#include <map/MapLayeredPush.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace dwe::render {

namespace {

// The side of a cell, in background pixels, how many texels a side are read of it, and how many
// times the cells are spread over their neighbours.
constexpr float CellSide = 8.0F;
constexpr std::size_t Reads = 4;
constexpr int Spreads = 2;
// The share of a cell that must be in sight for its light to count.
constexpr float LeastOpen = 0.01F;
// How many times darker by day than most of the map a ground may be for the shadow it lies in.
constexpr float DeepestShadow = 3.5F;
// What keeps a black ground from having any light at all.
constexpr float Least = 0.01F;
// lampsLit in map_picture.slang.
constexpr float LampRise = 0.05F;
// A lamp shines on who stands by it more than on the ground, which it only grazes.
constexpr float LampOnModels = 1.3F;

constexpr glm::vec3 Brightness{0.2126F, 0.7152F, 0.0722F};
// How much of the ground's hue a model takes, the light it keeps on a black ground, also in a
// battle, and the most it takes, by a lamp.
constexpr float Hue = 0.75F;
constexpr float DarkestModel = 0.135F;
constexpr float DarkestFighter = 0.24F;
constexpr float BrightestModel = 1.12F;
constexpr float MostHue = 8.0F;
// The light where colours begin to go, how fast they do, and the most they lose.
constexpr float PaleBelow = 0.9F;
constexpr float Pales = 1.05F;
constexpr float Palest = 0.275F;
constexpr float StoredPower = 1.0F / 2.2F;
// The night on a character, where the moon stands, and how far from the feet a lamp is looked for,
// in background pixels.
constexpr glm::vec3 NightModel{0.50F, 0.62F, 0.86F};
constexpr glm::vec2 MoonSide{0.7071F, 0.7071F};
constexpr float LampReach = 16.0F;
constexpr float LampOverMoon = 3.0F;

glm::vec3 toLinear(glm::vec3 stored) {
  return glm::mix(glm::pow((stored + 0.055F) / 1.055F, glm::vec3{2.4F}), stored / 12.92F,
                  glm::lessThanEqual(stored, glm::vec3{0.04045F}));
}

glm::vec3 toStored(glm::vec3 linear) {
  const glm::vec3 light = glm::max(linear, 0.0F);
  return glm::mix((1.055F * glm::pow(light, glm::vec3{1.0F / 2.4F})) - 0.055F, light * 12.92F,
                  glm::lessThanEqual(light, glm::vec3{0.0031308F}));
}

// changedLight in map_picture.slang.
glm::vec3 changedLight(glm::vec3 light, glm::vec3 change) {
  const glm::vec3 left = light * glm::exp(glm::min(change, 0.0F) / glm::max(light, 0.0001F));
  return left + glm::max(change, 0.0F);
}

glm::vec4 texel(const assets::Image& image, glm::vec2 place) {
  constexpr std::size_t Channels = 4;
  const glm::vec2 size{image.width, image.height};
  const auto at = glm::uvec2{glm::clamp(place * size, glm::vec2{0.0F}, size - 1.0F)};
  const std::size_t first = ((std::size_t{at.y} * image.width) + at.x) * Channels;
  glm::vec4 value{0.0F};
  for (std::size_t channel = 0; channel < Channels; ++channel) {
    value[static_cast<glm::length_t>(channel)] =
        static_cast<float>(image.pixels[first + channel]) / 255.0F;
  }
  return value;
}

glm::vec3 relit(glm::vec3 day, const assets::Image& light, float top, glm::vec2 place) {
  const glm::vec3 value{texel(light, place)};
  return glm::clamp(((day + assets::RelightOffset) * top * value * value) - assets::RelightOffset,
                    0.0F, 1.0F);
}

// Across and down, a quarter to each neighbour.
void spreadCells(std::vector<glm::vec4>& cells, std::size_t columns) {
  for (const std::size_t step : {std::size_t{1}, columns}) {
    const std::vector<glm::vec4> before = cells;
    const std::size_t length = step == 1 ? columns : cells.size() / columns;
    for (std::size_t cell = 0; cell < cells.size(); ++cell) {
      const std::size_t along = (cell / step) % length;
      const std::size_t low = along > 0 ? cell - step : cell;
      const std::size_t high = along + 1 < length ? cell + step : cell;
      cells[cell] = (before[low] + (2.0F * before[cell]) + before[high]) / 4.0F;
    }
  }
}

// Leaves each cell the mean of its open ground, whose share is in w; one with none takes it from
// the nearest that have some.
void fillHidden(std::vector<glm::vec4>& cells, std::size_t columns) {
  const auto settle = [](glm::vec4& cell) {
    cell = cell.w > LeastOpen ? cell / cell.w : glm::vec4{0.0F};
  };
  const auto hidden = [](glm::vec4 cell) { return cell.w == 0.0F; };
  std::ranges::for_each(cells, settle);
  if (std::ranges::all_of(cells, hidden)) {
    return;
  }
  while (std::ranges::any_of(cells, hidden)) {
    std::vector<glm::vec4> wider = cells;
    spreadCells(wider, columns);
    for (std::size_t cell = 0; cell < cells.size(); ++cell) {
      if (hidden(cells[cell])) {
        cells[cell] = wider[cell];
        settle(cells[cell]);
      }
    }
  }
}

} // namespace

MapGroundLight MapGroundLight::of(const assets::MapImages& images,
                                  const std::optional<assets::MapLayerImages>& layers,
                                  glm::vec2 mapSize) {
  MapGroundLight light;
  const bool changes = layers
                           ? assets::hasOtherHours(layers->layers) || !layers->layers.lights.empty()
                           : images.backgroundPalettes.size() > 1;
  if (!changes || mapSize.x < 1.0F || mapSize.y < 1.0F) {
    return light;
  }
  light.columns_ = static_cast<std::size_t>(std::ceil(mapSize.x / CellSide));
  light.rows_ = static_cast<std::size_t>(std::ceil(mapSize.y / CellSide));
  if (layers) {
    if (const auto& cover = layers->layers.cover) {
      light.cover_ = layers->find(cover->picture);
    }
    light.takeHours(*layers);
    light.takeLamps(*layers);
    light.cover_ = nullptr;
  } else {
    light.takeHours(images);
  }
  const Cells& day = light.hours_[assets::DayHour];
  if (day.empty()) {
    return {};
  }
  std::vector<float> levels(day.size());
  std::ranges::transform(day, levels.begin(),
                         [](glm::vec3 color) { return glm::dot(color, Brightness); });
  const auto middle = levels.begin() + static_cast<std::ptrdiff_t>(levels.size() / 2);
  std::ranges::nth_element(levels, middle);
  light.dayLevel_ = *middle;
  return light;
}

void MapGroundLight::takeHours(const assets::MapLayerImages& layers) {
  const auto& hours = layers.layers.hours;
  const assets::Image* day =
      hours[assets::DayHour] ? layers.find(hours[assets::DayHour]->picture) : nullptr;
  for (std::size_t hour = 0; day != nullptr && hour < hours.size(); ++hour) {
    if (!hours[hour]) {
      continue;
    }
    if (const assets::Image* light = layers.find(hours[hour]->relight)) {
      hours_[hour] = cellsOf([&](glm::vec2 place) {
        return relit(glm::vec3{texel(*day, place)}, *light, hours[hour]->top, place);
      });
    } else if (const assets::Image* own = layers.find(hours[hour]->picture)) {
      hours_[hour] = cellsOf([&](glm::vec2 place) { return glm::vec3{texel(*own, place)}; });
    }
  }
}

void MapGroundLight::takeHours(const assets::MapImages& images) {
  const std::size_t count = std::min(hours_.size(), images.backgroundPalettes.size());
  for (std::size_t hour = 0; hour < count; ++hour) {
    if (images.replacement && hour < images.replacement->variants.size()) {
      hours_[hour] = cellsOf([&](glm::vec2 place) {
        return glm::vec3{texel(images.replacement->variants[hour], place)};
      });
      continue;
    }
    const assets::IndexedImage& background = images.background;
    const auto& palette = images.backgroundPalettes[hour];
    hours_[hour] = cellsOf([&](glm::vec2 place) {
      const glm::vec2 size{background.width, background.height};
      const auto at = glm::uvec2{glm::clamp(place * size, glm::vec2{0.0F}, size - 1.0F)};
      const std::size_t index = background.indices[(std::size_t{at.y} * background.width) + at.x];
      const assets::PaletteColor color =
          index < palette.size() ? palette[index] : assets::PaletteColor{};
      return glm::vec3{color.red, color.green, color.blue} / 255.0F;
    });
  }
}

void MapGroundLight::takeLamps(const assets::MapLayerImages& layers) {
  const auto& lights = layers.layers.lights;
  const assets::Image* moments = layers.find(LampMomentsName);
  for (std::size_t lamp = 0; lamp < lights.size() && lamp < lamps_.size(); ++lamp) {
    const assets::Image* picture = layers.find(lights[lamp].picture);
    if (picture == nullptr) {
      continue;
    }
    lamps_[lamp] = cellsOf([&](glm::vec2 place) { return glm::vec3{texel(*picture, place)}; });
    for (std::size_t hour = assets::DayHour + 1; hour < hours_.size(); ++hour) {
      // The pictures of the hours have the lamps in them, unless they are apart.
      const float inside = lights[lamp].apart ? 0.0F : lights[lamp].strength[hour];
      const float more = (LampOnModels - 1.0F) * inside;
      std::ranges::transform(hours_[hour], lamps_[lamp], hours_[hour].begin(),
                             [&](glm::vec3 lit, glm::vec3 own) { return lit + (more * own); });
    }
    std::ranges::for_each(lamps_[lamp], [](glm::vec3& own) { own *= LampOnModels; });
    if (moments != nullptr && !moments->pixels.empty()) {
      const auto channel = static_cast<glm::length_t>(lamp);
      moments_[lamp] = cellsOf(
          [&](glm::vec2 place) { return toStored(glm::vec3{texel(*moments, place)[channel]}); });
    }
  }
}

MapGroundLight::Cells MapGroundLight::cellsOf(const Picture& picture) const {
  std::vector<glm::vec4> sums(columns_ * rows_);
  const glm::vec2 count{columns_, rows_};
  for (std::size_t cell = 0; cell < sums.size(); ++cell) {
    const glm::vec2 corner{cell % columns_, cell / columns_};
    for (std::size_t read = 0; read < Reads * Reads; ++read) {
      const glm::vec2 inside = (glm::vec2{read % Reads, read / Reads} + 0.5F) / float{Reads};
      const glm::vec2 place = (corner + inside) / count;
      const float open = cover_ == nullptr ? 1.0F : 1.0F - texel(*cover_, place).a;
      sums[cell] += open * glm::vec4{toLinear(picture(place)), 1.0F} / float{Reads * Reads};
    }
  }
  for (int spread = 0; spread < Spreads; ++spread) {
    spreadCells(sums, columns_);
  }
  fillHidden(sums, columns_);
  Cells cells(sums.size());
  std::ranges::transform(sums, cells.begin(), [](glm::vec4 sum) { return glm::vec3{sum}; });
  return cells;
}

glm::vec3 MapGroundLight::read(const Cells& cells, glm::vec2 pixel) const {
  const glm::vec2 last{columns_ - 1, rows_ - 1};
  const glm::vec2 place = glm::clamp((pixel / CellSide) - 0.5F, glm::vec2{0.0F}, last);
  const glm::vec2 low = glm::floor(place);
  const glm::vec2 high = glm::min(low + 1.0F, last);
  const glm::vec2 part = place - low;
  const auto cell = [&](float x, float y) {
    return cells[(static_cast<std::size_t>(y) * columns_) + static_cast<std::size_t>(x)];
  };
  return glm::mix(glm::mix(cell(low.x, low.y), cell(high.x, low.y), part.x),
                  glm::mix(cell(low.x, high.y), cell(high.x, high.y), part.x), part.y);
}

glm::vec3 MapGroundLight::at(glm::vec2 pixel, const LayeredPush& shown) const {
  const float total = shown.weight[0] + shown.weight[1] + shown.weight[2];
  if (empty() || total <= 0.0F) {
    return glm::vec3{1.0F};
  }
  const glm::vec3 day = read(hours_[assets::DayHour], pixel);
  glm::vec3 stored{0.0F};
  for (std::size_t hour = 0; hour < hours_.size(); ++hour) {
    stored += shown.weight[hour] * toStored(hours_[hour].empty() ? day : read(hours_[hour], pixel));
  }
  const glm::vec3 now = toLinear(stored * glm::vec3{shown.tint[0], shown.tint[1], shown.tint[2]});
  // By day a fire that flickers leaves the characters as they are, and so does a shadow; later on
  // what the sun left in the shade is as dark as the rest.
  const float past = std::min(4.0F * (1.0F - shown.weight[assets::DayHour]), 1.0F);
  const float shade =
      glm::clamp(dayLevel_ / std::max(glm::dot(day, Brightness), Least), 1.0F, DeepestShadow);
  glm::vec3 change{0.0F};
  for (std::size_t lamp = 0; past > 0.0F && lamp < lamps_.size(); ++lamp) {
    if (lamps_[lamp].empty()) {
      continue;
    }
    const float moment =
        moments_[lamp].empty() ? 0.0F : read(moments_[lamp], pixel).x * (1.0F - LampRise);
    const float lit = shown.evening >= 1.0F || shown.evening <= 0.0F
                          ? std::min(shown.evening, 1.0F)
                          : glm::smoothstep(moment, moment + LampRise, shown.evening);
    change += past * (shown.lampChange[lamp] + (shown.lampEvening[lamp] * lit)) *
              read(lamps_[lamp], pixel);
  }
  return (changedLight(now, change) + Least) / ((day * glm::mix(1.0F, shade, past)) + Least);
}

glm::vec2 MapGroundLight::lampSide(glm::vec2 pixel, const LayeredPush& shown) const {
  const auto level = [&](float x, float y) {
    return glm::dot(at(pixel + glm::vec2{x, y}, shown), Brightness);
  };
  return {level(LampReach, 0.0F) - level(-LampReach, 0.0F),
          level(0.0F, -LampReach) - level(0.0F, LampReach)};
}

glm::vec3 modelLight(glm::vec3 ground, float fighting) {
  const float darkest = glm::mix(DarkestModel, DarkestFighter, fighting);
  glm::vec3 light = glm::mix(glm::vec3{glm::dot(ground, Brightness)}, ground, Hue);
  const float level = glm::dot(light, Brightness);
  const float kept = glm::length(glm::vec2{level, darkest}) / std::hypot(1.0F, darkest);
  // A ground with hardly any light has no hue to go by.
  light *= std::min(kept / std::max(level, Least), MostHue);
  light += std::max(kept - glm::dot(light, Brightness), 0.0F);
  light *= std::min(BrightestModel / std::max({light.r, light.g, light.b}), 1.0F);
  return glm::pow(light, glm::vec3{StoredPower});
}

float modelPaleness(glm::vec3 modelLight) {
  return glm::clamp(Pales * (PaleBelow - glm::dot(modelLight, Brightness)), 0.0F, Palest);
}

glm::vec3 nightLight(glm::vec3 modelLight, float night, float fighting) {
  const float level = glm::dot(modelLight, Brightness);
  const glm::vec3 full = NightModel / glm::mix(1.0F, glm::dot(NightModel, Brightness), fighting);
  return glm::mix(modelLight, level * full, night * modelPaleness(modelLight) / Palest);
}

glm::vec2 rimSide(glm::vec2 lampSide) {
  const glm::vec2 side = MoonSide + (LampOverMoon * lampSide);
  return side / std::max(glm::length(side), 1.0F);
}

} // namespace dwe::render
