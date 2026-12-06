#include <CoreLog.hpp>
#include <SessionStoryStageLink.hpp>

#include <cstdint>
#include <optional>

namespace dwe::session {

std::optional<std::int64_t> StoryActorsLink::slotOf(std::int64_t character) const {
  if (target_ == nullptr) {
    core::logDebug("[port:story] scriptIdToEntityId (script_value.c): no stage for character {}",
                   character);
    return std::nullopt;
  }
  return target_->slotOf(character);
}

glm::vec3 StoryActorsLink::position(std::int64_t character) const {
  return target_ != nullptr ? target_->position(character) : glm::vec3{};
}

float StoryActorsLink::yaw(std::int64_t character) const {
  return target_ != nullptr ? target_->yaw(character) : 0.0F;
}

void StoryActorsLink::turn(std::int64_t character, float yaw) {
  if (target_ != nullptr) {
    target_->turn(character, yaw);
  }
}

void StoryActorsLink::place(std::int64_t character, glm::vec3 position) {
  if (target_ != nullptr) {
    target_->place(character, position);
  }
}

void StoryActorsLink::drive(std::int64_t character, glm::vec3 velocity, game::story::Glide glide) {
  if (target_ != nullptr) {
    target_->drive(character, velocity, glide);
  }
}

void StoryActorsLink::animate(std::int64_t character, std::int64_t animation) {
  if (target_ != nullptr) {
    target_->animate(character, animation);
  }
}

float StoryActorsLink::groundSpeed(std::int64_t character, std::int64_t animation) const {
  return target_ != nullptr ? target_->groundSpeed(character, animation) : 0.0F;
}

float StoryActorsLink::fieldSpeed(std::int64_t character, bool running) const {
  return target_ != nullptr ? target_->fieldSpeed(character, running) : 0.0F;
}

bool StoryActorsLink::wouldTouchCharacter(std::int64_t character) const {
  return target_ != nullptr && target_->wouldTouchCharacter(character);
}

void StoryActorsLink::panCamera(glm::vec3 focus, float seconds) {
  if (target_ != nullptr) {
    target_->panCamera(focus, seconds);
  }
}

bool StoryActorsLink::cameraPanning() const {
  return target_ != nullptr && target_->cameraPanning();
}

void StoryActorsLink::shiftCamera(glm::vec3 by) {
  if (target_ != nullptr) {
    target_->shiftCamera(by);
  }
}

void StoryActorsLink::resetOrigin(std::int64_t character) {
  if (target_ != nullptr) {
    target_->resetOrigin(character);
  }
}

// Without a stage there is no object to turn: the turn is over at once.
bool StoryActorsLink::turnMapObject(std::int64_t object, std::int64_t direction) {
  return target_ == nullptr || target_->turnMapObject(object, direction);
}

std::optional<glm::ivec2> StoryActorsLink::mapSpritePosition(std::int64_t object) const {
  return target_ != nullptr ? target_->mapSpritePosition(object) : std::nullopt;
}

void StoryActorsLink::placeMapSprite(std::int64_t object, glm::ivec2 position) {
  if (target_ != nullptr) {
    target_->placeMapSprite(object, position);
  }
}

} // namespace dwe::session
