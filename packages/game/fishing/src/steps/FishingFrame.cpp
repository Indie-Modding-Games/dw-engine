#include "steps/FishingFrame.hpp"

#include <utility>

#include "fishing_math.hpp"

namespace dwe::game::fishing {

std::int32_t FishingFrame::roll(std::int32_t min, std::int32_t max) {
  if (max < min) {
    std::swap(min, max);
  }
  return min + random.below(max - min + 1);
}

void FishingFrame::emit(FishingEventKind kind, std::int32_t value) {
  out.events.push_back({.kind = kind, .value = value});
}

void FishingFrame::emitAt(FishingEventKind kind, std::int32_t value, glm::vec3 position) {
  FishingEvent event{.kind = kind, .value = value};
  event.position = position;
  out.events.push_back(event);
}

void FishingFrame::sound(std::int32_t sound) {
  emit(FishingEventKind::Sound, sound);
}

void FishingFrame::animate(std::int32_t animation) {
  emit(FishingEventKind::Animation, animation);
}

void FishingFrame::message(FishingMessage message, glm::vec3 at) {
  emitAt(FishingEventKind::Message, static_cast<std::int32_t>(message), at);
}

std::optional<glm::vec2> FishingFrame::visibleScreen(glm::vec3 world) const {
  const std::optional<glm::vec2> screen = view.toScreen(world);
  if (!screen) {
    return std::nullopt;
  }
  const glm::vec2 min = view.screenMin();
  const glm::vec2 max = view.screenMax();
  if (screen->x < min.x || screen->x > max.x || screen->y < min.y || screen->y > max.y) {
    return std::nullopt;
  }
  return screen;
}

bool FishingFrame::onWater(glm::vec3 world) const {
  const std::optional<glm::vec2> screen = visibleScreen(world);
  return screen && isWaterOnScreen(*screen);
}

bool FishingFrame::isWaterOnScreen(glm::vec2 screen) const {
  return isWater(setup.place.shoreline, setup.rules.shoreByY, glm::ivec2{screen});
}

bool FishingFrame::withinCastRange(glm::vec3 position, std::int32_t extra) const {
  return groundDistance(input.player, position) <=
         static_cast<float>(setup.place.castRange + extra);
}

} // namespace dwe::game::fishing
