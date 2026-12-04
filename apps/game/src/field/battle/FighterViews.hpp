#pragma once

#include <dwe/assets/model_data.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "battle_motion.hpp"
#include "fighter_figure.hpp"

namespace dwe::app {

class ActorPoses;
class BattleVisuals;
struct BattleVisualsState;
class FieldCamera;
struct FieldCast;
struct FieldCore;

class FighterViews {
public:
  FighterViews(FieldCore& core, FieldCast& cast, ActorPoses& actorPoses,
               BattleVisuals& battleVisuals, FieldCamera& fieldCamera,
               BattleVisualsState& battleVisualsState)
      : core_(core), cast_(cast), actorPoses_(actorPoses), battleVisuals_(battleVisuals),
        fieldCamera_(fieldCamera), battleVisualsState_(battleVisualsState) {}
  // Where a held fighter's feet show in the window, as fractions of its size (utils.c:
  // getEntityScreenPos(entity, 0): the root of its model, which stands where it stands); nothing
  // when the field does not draw it or it is behind the camera.
  [[nodiscard]] std::optional<glm::vec2> fighterFeetOnWindow(std::optional<std::int32_t> npc) const;
  // Where one node of a held fighter's model shows in the window, as fractions of its size
  // (utils.c: getEntityScreenPos(entity, node): the origin of that object as the pose leaves it);
  // nothing when the field does not draw the fighter, the node is no joint of its skin or it is
  // behind the camera.
  // `rightward` moves the point that many world units to the screen's right first (std_main.c:
  // STD_renderPlayerMarker shifts its mark by the fighter's half radius at the node's depth).
  [[nodiscard]] std::optional<glm::vec2> fighterNodeOnWindow(std::optional<std::int32_t> npc,
                                                             std::uint32_t node,
                                                             float rightward = 0.0F) const;
  // Where one node of the player's model shows in the window, as fractions of its size (utils.c:
  // getEntityScreenPos(ENTITY_TABLE[0], node), as for a fighter's); nothing when the node is no
  // joint of its skin or it is behind the camera.
  [[nodiscard]] std::optional<glm::vec2> playerNodeOnWindow(std::uint32_t node) const;
  // Whether the held fighter's clip, the figure's, has played through once (anim.c: animFlag 1
  // off); true when the field does not show it.
  [[nodiscard]] bool fighterPlayedThrough(std::optional<std::int32_t> npc,
                                          const FighterFigure& figure);
  // The model a held fighter is drawn with; null when the field does not draw it.
  [[nodiscard]] const assets::ModelData* fighterModel(std::optional<std::int32_t> npc) const;
  // The joint of a held fighter's model a technique effect's joint is (Actor::effectJoints): the
  // same one unless its clips were made from another skeleton.
  [[nodiscard]] std::int32_t fighterEffectJoint(std::optional<std::int32_t> npc,
                                                std::int32_t joint) const;
  // A held fighter's pose now, one local transform per node of fighterModel(npc); nothing when the
  // field does not draw it.
  [[nodiscard]] std::optional<std::span<const assets::NodeTransform>>
  fighterPose(std::optional<std::int32_t> npc) const;
  // The bones from the root to a technique effect's joint of a held fighter, posed now
  // (boneChain); nothing when the field does not draw it.
  [[nodiscard]] std::optional<std::vector<game::battle::BonePose>>
  fighterEffectChain(std::optional<std::int32_t> npc, std::int32_t joint) const;
  // Where each stun sign over a fighter stands (the foot of its post), as fractions of
  // the window; the sign itself is the original's size on screen (screens: stun_signs.hpp).
  [[nodiscard]] std::vector<glm::vec2> stunSignsOnWindow() const;

private:
  FieldCore& core_;
  FieldCast& cast_;
  ActorPoses& actorPoses_;
  BattleVisuals& battleVisuals_;
  FieldCamera& fieldCamera_;
  BattleVisualsState& battleVisualsState_;
};

} // namespace dwe::app
