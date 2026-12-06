#pragma once

#include <SceneComponents.hpp>
#include <SceneWorld.hpp>
#include <ScriptMotion.hpp>
#include <StoryPorts.hpp>

#include <optional>

namespace dwe::app {

class FieldFeature;

// The story's stage on the field: the characters and the camera its scripted moves drive
// (game::story::ScriptMotion). The player and the partner are on every map; the map's NPCs are
// the field's (game::field::FieldNpcs), by script id.
class StoryStage final : public game::story::ScriptActorsPort {
public:
  // The scene must outlive the stage.
  explicit StoryStage(FieldFeature& scene) : scene_{&scene} {}

  [[nodiscard]] std::optional<std::int64_t> slotOf(std::int64_t character) const override;
  [[nodiscard]] glm::vec3 position(std::int64_t character) const override;
  [[nodiscard]] float yaw(std::int64_t character) const override;
  void turn(std::int64_t character, float yaw) override;
  void place(std::int64_t character, glm::vec3 position) override;
  void drive(std::int64_t character, glm::vec3 velocity, game::story::Glide glide) override;
  void animate(std::int64_t character, std::int64_t animation) override;
  [[nodiscard]] float groundSpeed(std::int64_t character, std::int64_t animation) const override;
  [[nodiscard]] float fieldSpeed(std::int64_t character, bool running) const override;
  [[nodiscard]] bool wouldTouchCharacter(std::int64_t character) const override;
  void panCamera(glm::vec3 focus, float seconds) override;
  [[nodiscard]] bool cameraPanning() const override;
  void shiftCamera(glm::vec3 by) override;
  void resetOrigin(std::int64_t character) override;
  [[nodiscard]] bool turnMapObject(std::int64_t object, std::int64_t direction) override;
  [[nodiscard]] std::optional<glm::ivec2> mapSpritePosition(std::int64_t object) const override;
  void placeMapSprite(std::int64_t object, glm::ivec2 position) override;

private:
  FieldFeature* scene_;
};

} // namespace dwe::app
