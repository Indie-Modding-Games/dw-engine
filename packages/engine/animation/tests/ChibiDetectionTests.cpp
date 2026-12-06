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

using dwe::animation::BodyPart;
using dwe::animation::BodyRatio;
using dwe::animation::BodyShape;
using dwe::animation::buildChibiRig;
using dwe::animation::ChibiRig;
using dwe::animation::classifyChibi;
using dwe::animation::fixtures::biped;
using dwe::animation::fixtures::madeUpBiped;
using dwe::assets::ModelData;

TEST_CASE("chibi: a made-up upright body is a biped with two arms, two legs and a head") {
  const ModelData model = madeUpBiped();
  const auto found = classifyChibi(model);
  CHECK(found.shape == BodyShape::Biped);
  CHECK(found.legs == 2);
  CHECK(found.arms == 2);
  CHECK(found.head == std::optional<std::uint32_t>{4});
  CHECK(found.parts[2] == BodyPart::Trunk);
  CHECK(found.parts[3] == BodyPart::Trunk);
  CHECK(found.parts[6] == BodyPart::Arm);
  CHECK(found.parts[12] == BodyPart::Leg);
}

TEST_CASE("chibi: the detector's edge: a model just outside the range changes only a little") {
  const ModelData model = madeUpBiped();
  const auto found = classifyChibi(model);
  const auto own = dwe::animation::measureBody(model, found, dwe::animation::restJoints(model));
  // A profile made around the model's own ratios: it is chibi as it is.
  dwe::animation::ChibiProfile profile;
  auto& shape = profile.shapes[BodyShape::Biped];
  for (std::size_t r = 0; r < dwe::animation::BodyRatioCount; ++r) {
    if (own.ratios[r]) {
      shape.ranges[r] = dwe::animation::ChibiRange{.low = *own.ratios[r] * 0.9F,
                                                   .median = *own.ratios[r],
                                                   .high = *own.ratios[r] * 1.1F,
                                                   .samples = 10};
    }
  }
  CHECK(buildChibiRig(model, profile).alreadyChibi);
  // Its head just under the range: the head grows by about as little.
  const auto head = static_cast<std::size_t>(BodyRatio::HeadSize);
  const float value = *own.ratios[head];
  shape.ranges[head] = dwe::animation::ChibiRange{
      .low = value * 1.01F, .median = value * 1.5F, .high = value * 2.0F, .samples = 10};
  const ChibiRig near = buildChibiRig(model, profile);
  CHECK_FALSE(near.alreadyChibi);
  CHECK(near.active);
  CHECK(near.outside[head]);
  CHECK(near.proportions.head > 1.0F);
  CHECK(near.proportions.head < 1.05F);
  // Far under it (half the low end and less), its width too: toward the middle.
  shape.ranges[head] = dwe::animation::ChibiRange{
      .low = value * 2.0F, .median = value * 2.5F, .high = value * 3.0F, .samples = 10};
  const auto width = static_cast<std::size_t>(BodyRatio::HeadWidth);
  const float wide = *own.ratios[width];
  shape.ranges[width] = dwe::animation::ChibiRange{
      .low = wide * 2.0F, .median = wide * 2.5F, .high = wide * 3.0F, .samples = 10};
  const ChibiRig far = buildChibiRig(model, profile);
  CHECK(*far.drawn[BodyRatio::HeadSize] > value * 2.2F);
}
