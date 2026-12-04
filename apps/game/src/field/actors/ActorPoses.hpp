#pragma once

#include <dwe/scene/components.hpp>
#include <dwe/scene/world.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>

#include "chibi_style.hpp"
#include "field/actors/FieldActor.hpp"

namespace dwe::app {

struct FieldCast;
struct FieldCore;

struct ActorPosesState {
  ChibiMode chibiMode = ChibiMode::External;
  ChibiStyleData chibiStyle;
  // Scratch for the matrices drawn with the chibi style.
  mutable ChibiJoints chibiJoints;
};

class ActorPoses {
public:
  ActorPoses(FieldCore& core, FieldCast& cast, ActorPosesState& state)
      : core_(core), cast_(cast), state_(state) {}
  // The player turns to the partner (Field::playerFacePartner).
  void playerFacePartner();
  // A point in the space of one of the player's model nodes (the original's object index), in
  // original axes and units, in the world; nothing if the node is no joint of the skin.
  [[nodiscard]] std::optional<glm::vec3> playerNodePoint(std::uint32_t node,
                                                         glm::vec3 offset) const;
  // The transform of one of the player's model nodes in the world (fish.c: FISH_getBoneTransform),
  // in the world's axes; nothing if the node is no joint of the skin.
  [[nodiscard]] std::optional<glm::mat4> playerNodeTransform(std::uint32_t node) const;
  // The same point for any character drawn on the field: the player, the partner or an NPC, by
  // its entity (no offset: the node's origin); nothing for an entity not drawn or a node that is no
  // joint of its skin.
  [[nodiscard]] std::optional<glm::vec3> entityNodePoint(scene::Entity entity, std::uint32_t node,
                                                         glm::vec3 offset = glm::vec3{0.0F}) const;
  // Turns the player in place.
  void setPlayerYaw(float yaw);
  // Turns any character in place at once, drawn so this frame (a screen that runs instead of the
  // field, which interpolates no turn).
  void setEntityYaw(scene::Entity entity, float yaw);
  // The chibi style (chibi_style.hpp): whether the characters whose model comes from elsewhere
  // and is not chibi are drawn with the original's proportions, the drawing only (and the points
  // effects take from their bones).
  void setChibiMode(ChibiMode mode) { state_.chibiMode = mode; }
  [[nodiscard]] ChibiMode chibiMode() const { return state_.chibiMode; }
  // A point in the space of one of an actor's model nodes (the original's object index), in
  // original axes and units, in the world; nothing if the node is no joint of the skin.
  // The joint matrices an actor is drawn with: its pose's, or the chibi style's.
  [[nodiscard]] std::span<const glm::mat4> drawnJoints(const FieldActor& actor) const;
  // Where an actor stands and faces: its transform's, or, while update draws a held fighter with
  // smooth motion, its glide's.
  [[nodiscard]] scene::Pose heldPlace(const FieldActor& actor) const;
  // Where to draw an entity between two ticks: a held fighter's glide while update draws with
  // smooth motion, else Field::drawnPose.
  [[nodiscard]] scene::Pose drawnPose(scene::Entity entity, float alpha) const;
  [[nodiscard]] std::optional<glm::vec3> nodePoint(const FieldActor& actor, std::uint32_t node,
                                                   glm::vec3 offset) const;
  void submit(const FieldActor& actor, float alpha, const ActorLook& look);

private:
  FieldCore& core_;
  FieldCast& cast_;
  ActorPosesState& state_;
};

} // namespace dwe::app
