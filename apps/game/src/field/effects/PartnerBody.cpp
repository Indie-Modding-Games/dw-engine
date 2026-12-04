#include "field/effects/PartnerBody.hpp"

#include <dwe/animation/animation_player.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/scene/components.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/matrix.hpp>
#include <glm/vec4.hpp>

#include "field/actors/ActorPoses.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/actors/SpeciesModels.hpp"
#include "field/effects/SceneImages.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

glm::mat4 PartnerBody::world() const {
  const FieldActor& actor = *cast_.partnerActor;
  const auto& transform = core_.world.registry().get<scene::Transform>(actor.entity);
  return glm::scale(glm::rotate(glm::translate(glm::mat4{1.0F}, transform.position), transform.yaw,
                                glm::vec3{0.0F, 1.0F, 0.0F}),
                    core_.stage.partnerScale * species_.partnerSpeciesScale);
}

std::optional<glm::vec3> PartnerBody::bonePoint(std::uint32_t bone) const {
  const FieldActor& actor = *cast_.partnerActor;
  if (!actor.model->skin) {
    return std::nullopt;
  }
  // The drawn bone (the chibi style's when it draws this model).
  const auto joints = poses_.drawnJoints(actor);
  const auto& inverseBind = actor.model->skin->inverseBindMatrices;
  if (bone >= joints.size() || bone >= inverseBind.size()) {
    return std::nullopt;
  }
  // A skin matrix is the joint's model-space transform times its inverse bind matrix.
  return glm::vec3{world() * joints[bone] * glm::inverse(inverseBind[bone]) *
                   glm::vec4{0.0F, 0.0F, 0.0F, 1.0F}};
}

std::uint32_t PartnerBody::boneCount() const {
  return static_cast<std::uint32_t>(cast_.partnerActor->player->jointMatrices().size());
}

std::vector<BodyFace> PartnerBody::boneFaces(std::uint32_t bone) const {
  FieldActor& actor = *cast_.partnerActor;
  const auto joints = poses_.drawnJoints(actor);
  if (bone >= joints.size()) {
    return {};
  }
  return objectFaces(*actor.model, bone, world() * joints[bone],
                     [&](std::uint32_t image) { return images_.partnerImage(image); });
}

} // namespace dwe::app
