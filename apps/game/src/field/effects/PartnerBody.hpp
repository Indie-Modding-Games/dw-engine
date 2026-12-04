#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <vector>

#include "evolution/scene/EvolutionEffects.hpp"

namespace dwe::app {

class ActorPoses;
class SceneImages;
struct FieldCast;
struct FieldCore;
struct SpeciesModelsState;

// The partner as a scene's effects see it.
class PartnerBody final : public EvolutionBody {
public:
  PartnerBody(FieldCore& core, FieldCast& cast, ActorPoses& poses, SpeciesModelsState& species,
              SceneImages& images)
      : core_(core), cast_(cast), poses_(poses), species_(species), images_(images) {}
  [[nodiscard]] std::optional<glm::vec3> bonePoint(std::uint32_t bone) const override;
  [[nodiscard]] std::vector<BodyFace> boneFaces(std::uint32_t bone) const override;
  [[nodiscard]] std::uint32_t boneCount() const override;

private:
  // The partner's model to world (its place, facing and the stage's scale).
  [[nodiscard]] glm::mat4 world() const;

  FieldCore& core_;
  FieldCast& cast_;
  ActorPoses& poses_;
  SpeciesModelsState& species_;
  SceneImages& images_;
};

} // namespace dwe::app
