#pragma once

#include <AnimationChibi.hpp>

namespace dwe::animation::chibi {

// An arm or a leg: the limbs with a hand or a foot at their end.
[[nodiscard]] inline bool isArmOrLeg(BodyPart part) {
  return part == BodyPart::Arm || part == BodyPart::Leg;
}

// A part that stretches in length: arms, legs, necks, tails and wings.
[[nodiscard]] inline bool isLimbPart(BodyPart part) {
  return isArmOrLeg(part) || part == BodyPart::Neck || part == BodyPart::Tail ||
         part == BodyPart::Wing;
}

} // namespace dwe::animation::chibi
