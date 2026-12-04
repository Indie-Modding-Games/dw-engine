#pragma once

#include <dwe/scene/world.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>

namespace dwe::features::field {

// What the story's scenes do to the field's characters: the partner's and the player's scene clips,
// where they face and the points of their models' nodes.
class FieldActorsPort {
public:
  FieldActorsPort() = default;
  FieldActorsPort(const FieldActorsPort&) = delete;
  FieldActorsPort& operator=(const FieldActorsPort&) = delete;
  FieldActorsPort(FieldActorsPort&&) = delete;
  FieldActorsPort& operator=(FieldActorsPort&&) = delete;
  virtual ~FieldActorsPort();

  // The partner's clip (the original's id) instead of its motion's; `moves`: its root motion
  // carries it.
  virtual void playPartnerClip(std::optional<std::uint32_t> clip, bool moves) = 0;
  virtual void playPartnerClipOnce(std::uint32_t clip) = 0;
  [[nodiscard]] virtual bool partnerClipFinished() const = 0;
  [[nodiscard]] virtual double partnerClipFramesLeft() const = 0;
  // A clip held on the player instead of its motion's; a scene's runs while the field waits.
  virtual void setPlayerClip(std::optional<std::uint32_t> clip) = 0;
  virtual void playPlayerSceneClip(std::optional<std::uint32_t> clip) = 0;
  [[nodiscard]] virtual bool playerClipPlaying() const = 0;
  [[nodiscard]] virtual bool playerClipPlayedThrough() const = 0;
  virtual void setPlayerYaw(float yaw) = 0;
  virtual void setEntityYaw(scene::Entity entity, float yaw) = 0;
  // A point in the space of a model node (the original's object index), in the world.
  [[nodiscard]] virtual std::optional<glm::vec3> playerNodePoint(std::uint32_t node,
                                                                 glm::vec3 offset) const = 0;
  [[nodiscard]] virtual std::optional<glm::vec3>
  entityNodePoint(scene::Entity entity, std::uint32_t node, glm::vec3 offset) const = 0;
};

} // namespace dwe::features::field
