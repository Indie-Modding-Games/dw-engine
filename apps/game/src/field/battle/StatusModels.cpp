#include "field/battle/StatusModels.hpp"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string_view>
#include <vector>

#include "field/battle/BattleGlide.hpp"
#include "field/battle/BattleSpace.hpp"
#include "field/battle/BattleTypes.hpp"
#include "field/battle/BattleVisuals.hpp"
#include "field/battle/EffectModels.hpp"
#include "field/scene/FieldCore.hpp"

namespace dwe::app {

namespace {

using game::battle::StatusVisuals;
constexpr float One = 4096.0F;
constexpr float Percent = 100.0F;
// model/etcdat/feel_ef: three objects 0x78 units around and 0x78 over the condition point, a
// third of a turn apart (0xAA of _sin), each turned by its roll, the spin and a third more (0x555),
// tilted 0xE3 about z (BTL_renderConfusionEffect; BTL_CONFUSION_SCALE is 1).
constexpr std::string_view ConfusionModel = "model/etcdat/feel_ef";
constexpr float ConfusionRadius = 0x78;
constexpr float ConfusionLift = 0x78;
constexpr std::int32_t ConfusionApart = 0xAA;
constexpr std::int32_t ConfusionFacing = -0x400;
constexpr std::int32_t ConfusionThird = 0x555;
constexpr std::int32_t ConfusionTilt = 0xE3;
// model/etchi/mahi: a ring that falls from the sign's height to the feet over 15 frames, as wide as
// the species' radius (radius * 0x4000 / 350, from a tenth over its first 4 frames) and 3 high
// (BTL_STUN_SUB_EFFECT_SCALE 0x3000).
constexpr std::string_view StunRingModel = "model/etchi/mahi";
constexpr float StunRingFall = 0xF;
constexpr float StunRingWidth = 0x4000 / 350.0F;
constexpr float StunRingHeight = 0x3000 / One;
constexpr float StunRingGrowFrames = 4;
constexpr float StunRingFirstWidth = 0.1F;
constexpr float SignLift = 113.0F;
// libgte RotMatrix(0, y, z) = Ry · Rz in the original's axes, then F M F with F = diag(1, -1, -1)
// in the world's.
glm::mat4 rotationYZ(float y, std::int32_t z) {
  return worldAxes(matrixProduct(rotationAbout(y, 1), rotationAbout(static_cast<float>(z), 2)));
}

} // namespace

void StatusModels::submitStatusModels() {
  if (!battleVisualsState_.statusVisuals) {
    return;
  }
  std::vector<glm::mat4> joints;
  const auto submit = [&](const EffectModelEntry& entry, glm::vec3 at, const glm::mat4& turn) {
    if (entry.joints == 0) {
      return;
    }
    joints.assign(entry.joints, glm::mat4{0.0F});
    joints.front() = turn;
    core_.models->submit({.model = entry.handle,
                          .world = glm::translate(glm::mat4{1.0F}, at),
                          .joints = joints,
                          .tint = glm::vec4{1.0F}});
  };
  // Smooth motion: each between the last frame's and this one's (battle_glide.hpp).
  const StatusVisuals* last = battleVisuals_.lastStatusFrame();
  const float progress = battleVisualsState_.visualsProgress;
  if (const EffectModelEntry* model = effectModels_.statusModel(ConfusionModel)) {
    const auto& confusions = battleVisualsState_.statusVisuals->confusions();
    for (std::size_t index = 0; index < confusions.size(); ++index) {
      const auto& slot = confusions.at(index);
      const std::optional<StatusAnchor> anchor =
          slot ? battleVisuals_.statusAnchor(slot->fighter) : std::nullopt;
      if (!anchor) {
        continue;
      }
      const StatusVisuals::Confusion* before = lastFramesOf(
          last ? &last->confusions() : nullptr, index, *slot, [](const auto& was, const auto& is) {
            return was.fighter == is.fighter && was.offsets == is.offsets;
          });
      // Without the last frame's (no smooth motion, a new one) the frame's own, as the original.
      const float angleNow = before != nullptr ? between(static_cast<float>(before->angle),
                                                         static_cast<float>(slot->angle), progress)
                                               : static_cast<float>(slot->angle);
      const float spinNow = before != nullptr ? between(static_cast<float>(before->spin),
                                                        static_cast<float>(slot->spin), progress)
                                              : static_cast<float>(slot->spin);
      for (std::int32_t object = 0; object < 3; ++object) {
        const float angle = angleNow + static_cast<float>(object * ConfusionApart);
        const glm::vec3 offset{std::sin(sineRadiansOf(angle)) * ConfusionRadius, -ConfusionLift,
                               std::cos(sineRadiansOf(angle)) * ConfusionRadius};
        const float facing =
            spinNow + static_cast<float>(slot->offsets.at(static_cast<std::size_t>(object)) +
                                         ConfusionFacing + (object * ConfusionThird));
        submit(*model, anchor->condition + flipToWorld(offset), rotationYZ(facing, ConfusionTilt));
      }
    }
  }
  if (const EffectModelEntry* model = effectModels_.statusModel(StunRingModel)) {
    const auto& rings = battleVisualsState_.statusVisuals->stunRings();
    for (std::size_t index = 0; index < rings.size(); ++index) {
      const auto& slot = rings.at(index);
      const std::optional<StatusAnchor> anchor =
          slot ? battleVisuals_.statusAnchor(slot->fighter) : std::nullopt;
      if (!anchor) {
        continue;
      }
      const StatusVisuals::StunRing* before =
          lastFramesOf(last ? &last->stunRings() : nullptr, index, *slot,
                       [](const auto& was, const auto& is) { return was.fighter == is.fighter; });
      const float frame = before != nullptr ? betweenFrames(before->frame, slot->frame, progress)
                                            : static_cast<float>(slot->frame);
      const float top = static_cast<float>(anchor->body.height) * SignLift / Percent;
      const float height = frameLerp(top, anchor->feet.y, StunRingFall, frame);
      float width = static_cast<float>(anchor->body.radius) * StunRingWidth / One;
      if (frame < StunRingGrowFrames) {
        width = frameLerp(width * StunRingFirstWidth, width, StunRingGrowFrames, frame);
      }
      const glm::mat4 scale = glm::scale(glm::mat4{1.0F}, {width, StunRingHeight, width});
      submit(*model, {anchor->feet.x, height, anchor->feet.z}, scale);
    }
  }
}

} // namespace dwe::app
