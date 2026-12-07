#pragma once

#include <AnimationChibi.hpp>
#include <AnimationPlayer.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::animation::fixtures {

// The game pack's text file at this path inside the pack (DWE_GAME_PACK_DIR).
std::string gamePackText(std::string_view path);

// The game pack's profile of the original models' proportions (models/chibi_profile.yaml).
const ChibiProfile& gameProfile();

// The game pack's overrides (models/chibi.yaml).
ChibiOverrides gameOverrides();

// The comment header the generated profile starts with.
extern const std::string_view ProfileHeader;

// An upright body's sizes: the hips' height (the legs' length), the torso's length (hips to
// shoulders), the head's height and its width as a share of it, the arms' reach, the trunk's half
// width, the limbs' half thickness and the feet's length.
struct Figure {
  float leg = 85.0F;
  float torso = 75.0F;
  float head = 40.0F;
  float headWidth = 1.0F;
  float arm = 80.0F;
  float half = 30.0F;
  float limb = 5.0F;
  float foot = 28.0F;
};

// A made-up upright body of these sizes: bone 0 the entity's root, 1 the body's root, 2 the
// A made-up upright body of these sizes. It walks (clip 2).
assets::ModelData biped(const Figure& f);

// The first made-up body: an adult's proportions (a head a fifth of its height, long legs).
assets::ModelData madeUpBiped();

// A tall, thin adult: a head a tenth of its height, long arms and legs.
assets::ModelData tallThinHumanoid();

// A body drawn chibi from the start, like the original's: a head half its height, a short torso,
// short arms and legs.
assets::ModelData chibiBiped();

// A made-up body on four legs, facing +Z, with long legs, a long neck and a small head. It walks.
assets::ModelData longLeggedQuadruped();

// A made-up winged body, facing +Z: bone 0 the entity's root, 1 the body's root, 2 the pelvis, 3
// the chest, 4 the head, 5-6 and 7-8 the wings (spread sideways), 9-11 and 12-14 the legs (thigh,
// shin, foot), 15-16 the tail. A small head, long legs and long wings. It walks.
assets::ModelData longWingedBody();

// A made-up round body on two short legs of two bones each (thigh, foot), facing +Z, like the
// original's in-training ones: bone 0 the entity's root, 1 the body (a ball), 2 the mouth, 3 the
// tail, 4-5 and 6-7 the legs.
assets::ModelData roundBodyOnFeet();

struct Poses {
  std::vector<glm::mat4> original;
  std::vector<glm::mat4> chibi;
};

// The joints of a pose, as the original and drawn with the rig.
Poses jointsOf(const assets::ModelData& model, const ChibiRig& rig,
               std::span<const assets::NodeTransform> pose);

// The height of a joint's own vertices once skinned.
float heightOf(const assets::ModelData& model, std::span<const glm::mat4> joints,
               std::uint32_t joint);

// The ratios of a measure, own and drawn, with the range, for the log.
std::string describe(const ChibiRig& rig);

// How far a ratio is from a range, in its own scale (0 inside).
float distanceTo(float value, const ChibiRange& range);

// An animation player whose pose is also drawn with a rig, a step at a time.
class RigWalk {
public:
  RigWalk(const assets::ModelData& model, const ChibiRig& rig);

  bool play(std::uint32_t clipId) { return player_.play(clipId); }

  // Advances 1/60 s and draws the pose; the root motion of the step.
  glm::vec3 step();

  [[nodiscard]] const AnimationPlayer& player() const { return player_; }
  [[nodiscard]] std::span<const glm::mat4> chibi() const { return chibi_; }

private:
  const assets::ModelData& model_;
  const ChibiRig& rig_;
  AnimationPlayer player_;
  std::vector<glm::mat4> world_;
  std::vector<glm::mat4> chibi_;
};

// Walks the model for two seconds drawn with the rig: the worst distance between the feet's
// lowest point and the original's.
float walkGroundError(const assets::ModelData& model, const ChibiRig& rig);

} // namespace dwe::animation::fixtures
