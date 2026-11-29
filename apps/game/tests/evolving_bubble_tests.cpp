#include <doctest/doctest.h>

#include "evolving_bubble.hpp"

using dwe::app::evolvingBubbleFrame;
using dwe::app::EvolvingBubbleLastFrame;
using dwe::app::partnerBubblePlaced;

TEST_CASE("the evolving bubble shows on frames 1 to 51 of the ready wait, bursting on the last") {
  // bubble.c: tickConditionBubble: made with frameCount 0, one step a frame, the burst at 51, gone
  // once frameCount passes 50.
  CHECK(EvolvingBubbleLastFrame == 51);
  CHECK(evolvingBubbleFrame(0) == 0);
  CHECK(evolvingBubbleFrame(1) == 1);
  CHECK(evolvingBubbleFrame(15) == 15);
  CHECK(evolvingBubbleFrame(51) == 51);
  CHECK(evolvingBubbleFrame(52) == 0);
  // The ready wait lasts 56 frames (rules/original/evolution.yaml: wait_frames): the bubble is gone
  // before the scenery dims.
  CHECK(evolvingBubbleFrame(56) == 0);
  CHECK(evolvingBubbleFrame(-1) == 0);
}

TEST_CASE("the evolving bubble keeps its place while the walk up holds the partner") {
  // partnerTickEvolving holds the player and walks the partner up before the scene: the field is
  // held for care, as in the care scenes that show no bubble, but the evolving one still shows.
  CHECK(partnerBubblePlaced(false, false));
  CHECK_FALSE(partnerBubblePlaced(true, false));
  CHECK(partnerBubblePlaced(true, true));
}

TEST_CASE("in a shared world the partner's bubble hides under the player's menus and pages") {
  CHECK_FALSE(partnerBubblePlaced(false, false, true));
  CHECK_FALSE(partnerBubblePlaced(true, true, true));
  CHECK(partnerBubblePlaced(false, false, false));
}

TEST_CASE("the need bubble settles over the top of the partner as big as the field draws it") {
  // bubble.c: 20 below the top of the species' height, then 65 up: 45 over it at size 1.
  CHECK(dwe::app::partnerBubbleLift(400.0F, 1.0F) == doctest::Approx(445.0F));
  // A form a ruleset draws at 0.32 (field_scale) is 0.32 of its species' height tall.
  CHECK(dwe::app::partnerBubbleLift(1500.0F, 0.32F) == doctest::Approx(525.0F));
  CHECK(dwe::app::partnerBubbleLift(1500.0F, 0.32F) < dwe::app::partnerBubbleLift(1500.0F, 1.0F));
}
