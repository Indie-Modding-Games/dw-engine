#include <AnimationClipSampling.hpp>
#include <AnimationPlayer.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <fstream>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "ChibiFixtures.hpp"

using dwe::animation::AnimationPlayer;
using dwe::animation::BodyShape;
using dwe::animation::buildChibiRig;
using dwe::animation::ChibiRig;
using dwe::animation::lowestPoint;
using dwe::animation::fixtures::chibiBiped;
using dwe::animation::fixtures::describe;
using dwe::animation::fixtures::distanceTo;
using dwe::animation::fixtures::gameProfile;
using dwe::animation::fixtures::heightOf;
using dwe::animation::fixtures::jointsOf;
using dwe::animation::fixtures::longLeggedQuadruped;
using dwe::animation::fixtures::longWingedBody;
using dwe::animation::fixtures::madeUpBiped;
using dwe::animation::fixtures::Poses;
using dwe::animation::fixtures::RigWalk;
using dwe::animation::fixtures::roundBodyOnFeet;
using dwe::animation::fixtures::tallThinHumanoid;
using dwe::animation::fixtures::walkGroundError;
using dwe::assets::ModelData;
using dwe::assets::NodeTransform;

TEST_CASE("chibi: a tall, thin humanoid: the head grows, the legs shrink and the feet stay on "
          "the ground") {
  const ModelData model = tallThinHumanoid();
  const ChibiRig rig = buildChibiRig(model, gameProfile());
  REQUIRE(rig.active);
  std::vector<NodeTransform> rest(model.nodes.size());
  dwe::animation::restPose(model, rest);
  const Poses at = jointsOf(model, rig, rest);
  CHECK(lowestPoint(model, at.chibi) == doctest::Approx(lowestPoint(model, at.original)));
  CHECK(heightOf(model, at.chibi, 4) ==
        doctest::Approx(heightOf(model, at.original, 4) * rig.proportions.head * rig.size));
  CHECK(heightOf(model, at.chibi, 12) ==
        doctest::Approx(heightOf(model, at.original, 12) * rig.proportions.leg * rig.size));
  CHECK(heightOf(model, at.chibi, 3) ==
        doctest::Approx(heightOf(model, at.original, 3) * rig.proportions.torso * rig.size));
  // The head is a bigger share of the whole model.
  const auto top = [&](std::span<const glm::mat4> joints) {
    float high = -1e9F;
    for (const auto& vertex : model.primitives.front().vertices) {
      high = std::max(high, (joints[vertex.joints[0]] * glm::vec4{vertex.position, 1.0F}).y);
    }
    return high;
  };
  CHECK(heightOf(model, at.chibi, 4) / top(at.chibi) >
        1.5F * heightOf(model, at.original, 4) / top(at.original));
}

TEST_CASE("chibi: an external model already within the original's range is left exactly as it is") {
  const ModelData model = chibiBiped();
  const ChibiRig rig = buildChibiRig(model, gameProfile());
  MESSAGE(describe(rig));
  CHECK(rig.classification.shape == BodyShape::Biped);
  CHECK(rig.alreadyChibi);
  CHECK_FALSE(rig.active);
  CHECK(std::ranges::none_of(rig.outside, std::identity{}));
  // Walking, the matrices drawn are the pose's own, bit for bit.
  RigWalk walk{model, rig};
  REQUIRE(walk.play(2U));
  for (int frame = 0; frame < 60; ++frame) {
    walk.step();
    REQUIRE(std::memcmp(walk.chibi().data(), walk.player().jointMatrices().data(),
                        walk.chibi().size() * sizeof(glm::mat4)) == 0);
  }
}

TEST_CASE("chibi: external models outside the original's range are brought into it, the feet on "
          "the ground") {
  struct Case {
    const char* name;
    ModelData model;
    BodyShape shape;
  };
  for (const Case& test :
       {Case{"tall thin humanoid", tallThinHumanoid(), BodyShape::Biped},
        Case{"long-legged quadruped", longLeggedQuadruped(), BodyShape::Quadruped}}) {
    CAPTURE(test.name);
    const ChibiRig rig = buildChibiRig(test.model, gameProfile());
    MESSAGE(std::format("{}: {}", test.name, describe(rig)));
    REQUIRE(rig.classification.shape == test.shape);
    CHECK_FALSE(rig.alreadyChibi);
    REQUIRE(rig.active);
    // A small head grows and long legs shorten.
    CHECK(rig.proportions.head > 1.2F);
    CHECK(rig.proportions.leg < 1.0F);
    // Every ratio that was out of range ends in it, or (when a factor reached its bound) at least
    // much nearer.
    for (const auto ratio : dwe::animation::BodyRatios) {
      const auto own = rig.measure[ratio];
      const auto drawn = rig.drawn[ratio];
      const auto& range = rig.reference[ratio];
      if (!own || !drawn || !range) {
        continue;
      }
      CAPTURE(dwe::animation::nameOf(ratio));
      const float before = distanceTo(*own, *range);
      const float after = distanceTo(*drawn, *range);
      CHECK(after <= std::max(0.05F, 0.5F * before));
    }
    // Walking, the feet stay on the ground on every frame.
    CHECK(walkGroundError(test.model, rig) < 0.01F);
  }
}

namespace {

// A model's height and its length front to back, skinned with these matrices.
glm::vec2 extentOf(const ModelData& model, std::span<const glm::mat4> joints) {
  glm::vec3 low{1e9F};
  glm::vec3 high{-1e9F};
  for (const auto& vertex : model.primitives.front().vertices) {
    const glm::vec3 at{joints[vertex.joints[0]] * glm::vec4{vertex.position, 1.0F}};
    low = glm::min(low, at);
    high = glm::max(high, at);
  }
  return {high.y - low.y, high.z - low.z};
}

} // namespace

TEST_CASE("chibi: a reshaped model keeps its size: as tall upright, as tall and long on average on "
          "four legs") {
  struct Case {
    const char* name;
    ModelData model;
    BodyShape shape;
  };
  for (const Case& test :
       {Case{"tall thin humanoid", tallThinHumanoid(), BodyShape::Biped},
        Case{"long-winged body", longWingedBody(), BodyShape::Winged},
        Case{"long-legged quadruped", longLeggedQuadruped(), BodyShape::Quadruped}}) {
    CAPTURE(test.name);
    const ChibiRig rig = buildChibiRig(test.model, gameProfile());
    MESSAGE(std::format("{}: size x{:.2f}, {}", test.name, rig.size, describe(rig)));
    REQUIRE(rig.classification.shape == test.shape);
    REQUIRE(rig.active);
    std::vector<NodeTransform> rest(test.model.nodes.size());
    dwe::animation::restPose(test.model, rest);
    const Poses at = jointsOf(test.model, rig, rest);
    const glm::vec2 before = extentOf(test.model, at.original);
    const glm::vec2 after = extentOf(test.model, at.chibi);
    if (test.shape == BodyShape::Quadruped) {
      CHECK(std::sqrt(after.x * after.y) ==
            doctest::Approx(std::sqrt(before.x * before.y)).epsilon(0.02));
    } else {
      CHECK(after.x == doctest::Approx(before.x).epsilon(0.02));
    }
    CHECK(rig.drawn.height == doctest::Approx(after.x).epsilon(0.001));
    // The proportions change all the same: the head is a bigger share of the height.
    CHECK(*rig.drawn[dwe::animation::BodyRatio::Head] >
          1.2F * *rig.measure[dwe::animation::BodyRatio::Head]);
    CHECK(lowestPoint(test.model, at.chibi) ==
          doctest::Approx(lowestPoint(test.model, at.original)));
    CHECK(walkGroundError(test.model, rig) < 0.01F);
  }
}

TEST_CASE("chibi: a long-winged body is winged: its head grows and its legs and wings shorten") {
  const ModelData model = longWingedBody();
  const ChibiRig rig = buildChibiRig(model, gameProfile());
  MESSAGE(describe(rig));
  CHECK(rig.classification.shape == BodyShape::Winged);
  CHECK(rig.classification.wings == 2);
  CHECK(rig.classification.legs == 2);
  CHECK(rig.classification.arms == 0);
  REQUIRE(rig.active);
  CHECK(rig.proportions.head > 1.2F);
  CHECK(rig.proportions.leg < 1.0F);
  CHECK(rig.proportions.wing < 1.0F);
  CHECK(rig.size > 1.0F);
}

TEST_CASE("chibi: a round body on short two-bone legs stands on feet: it is left as it is") {
  const ModelData model = roundBodyOnFeet();
  // The skeleton alone reads as two legs...
  const auto parts = dwe::animation::classifyChibi(model);
  CHECK(parts.legs == 2);
  CHECK(parts.shape == BodyShape::Biped);
  // ...too short to be a biped's: no shape of the original's describes it, nothing is stretched.
  const ChibiRig rig = buildChibiRig(model, gameProfile());
  MESSAGE(describe(rig));
  CHECK(rig.classification.shape == BodyShape::Unknown);
  CHECK_FALSE(rig.active);
}

TEST_CASE("chibi: walking, the feet stay on the ground and the animation and root motion are the "
          "original's") {
  const ModelData model = madeUpBiped();
  const ChibiRig rig = buildChibiRig(model, gameProfile());
  RigWalk walk{model, rig};
  REQUIRE(walk.play(2U));
  float worst = 0.0F;
  glm::vec3 moved{0.0F};
  for (int frame = 0; frame < 120; ++frame) {
    moved += walk.step();
    for (const glm::mat4& joint : walk.chibi()) {
      REQUIRE(std::isfinite(joint[3][0] + joint[3][1] + joint[3][2]));
    }
    worst = std::max(worst, std::abs(lowestPoint(model, walk.chibi()) -
                                     lowestPoint(model, walk.player().jointMatrices())));
  }
  // The lowest point is the original's on every frame.
  CHECK(worst < 0.01F);
  // The style draws only: the player's pose, matrices and root motion are untouched.
  AnimationPlayer plain{model};
  REQUIRE(plain.play(2U));
  glm::vec3 plainMoved{0.0F};
  for (int frame = 0; frame < 120; ++frame) {
    plainMoved += plain.advance(1.0F / 60.0F);
  }
  CHECK(plainMoved == moved);
  CHECK(std::ranges::equal(plain.jointMatrices(), walk.player().jointMatrices()));
}
