#include <map/MapLayeredLight.hpp>
#include <map/MapLayeredMotion.hpp>
#include <map/MapLayeredQuads.hpp>
#include <map/MapPieceState.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numeric>

namespace dwe::render {

namespace {

// A burning lamp changes this many times a second: the whole ground is drawn again for it.
constexpr double LampSteps = 24.0;
// Seconds a lamp takes to light up or go out.
constexpr float LampTime = 0.4F;

// How much of each hour is shown. A palette that is no hour's, or a map of one light, is the day.
assets::PerHour<float> hourWeights(std::span<const double> palettes) {
  assets::PerHour<float> weights{};
  for (std::size_t palette = 0; palette < palettes.size(); ++palette) {
    weights[palette < weights.size() ? palette : assets::DayHour] +=
        static_cast<float>(palettes[palette]);
  }
  const float total = std::reduce(weights.begin(), weights.end());
  if (total <= 0.0F) {
    weights[assets::DayHour] = 1.0F;
    return weights;
  }
  std::ranges::transform(weights, weights.begin(), [total](float w) { return w / total; });
  return weights;
}

} // namespace

void MapLayeredLight::load(const assets::MapLayers& layers, const MapLayeredTextures& textures) {
  assets::MapHourNames ground;
  pictures_ = {};
  for (std::size_t hour = 0; hour < layers.hours.size(); ++hour) {
    if (const auto& picture = layers.hours[hour]) {
      ground[hour] = picture->picture;
      if (!picture->relight.empty()) {
        pictures_.light[hour] = textures.find(picture->relight).id.index;
        pictures_.top[hour] = picture->top;
      }
    }
  }
  ground_ = glm::uvec4{textures.find(ground), LayerLit};
  lamps_ = layers.lights;
  for (std::size_t lamp = 0; lamp < lamps_.size(); ++lamp) {
    pictures_.lamps[lamp] = textures.find(lamps_[lamp].picture).id.index;
  }
}

void MapLayeredLight::release() {
  lamps_.clear();
  lit_.clear();
}

void MapLayeredLight::update(double seconds, const MapSwitches& switches) {
  const bool fresh = lit_.size() != lamps_.size();
  lit_.resize(lamps_.size());
  for (std::size_t lamp = 0; lamp < lamps_.size(); ++lamp) {
    const auto& trigger = lamps_[lamp].trigger;
    const bool on = trigger && switches ? switches(*trigger) : lamps_[lamp].on;
    lit_[lamp] = fresh ? (on ? 1.0F : 0.0F) : eased(lit_[lamp], on, seconds, LampTime);
  }
}

void MapLayeredLight::apply(LayeredPush& push, std::span<const double> hours,
                            std::optional<double> seconds) const {
  push.light = pictures_.light;
  push.top = pictures_.top;
  push.lamps = pictures_.lamps;
  push.weight = hourWeights(hours);
  for (std::size_t lamp = 0; lamp < lamps_.size(); ++lamp) {
    const float burning =
        seconds ? lampLevel(lamps_[lamp], lamp, std::floor(*seconds * LampSteps) / LampSteps)
                : 1.0F;
    const float atStart = lamps_[lamp].on ? 1.0F : 0.0F;
    const float level = burning * (lamp < lit_.size() ? lit_[lamp] : atStart);
    push.lampChange[lamp] =
        lampChange(lamps_[lamp], level, mixed(lamps_[lamp].strength, push.weight));
  }
}

} // namespace dwe::render
