#include <AnimalCalls.hpp>

#include "AmbienceRig.hpp"

using namespace dwe::game::ambience;

TEST_CASE("the animals call at random moments with long silences") {
  AmbienceRig rig;
  rig.enter("wood01");
  int sinceLast = 10000;
  int calls = 0;
  bool left = false;
  bool right = false;
  for (int frame = 0; frame < 60 * 600; ++frame) {
    rig.frame();
    ++sinceLast;
    for (const AmbienceCall& call : rig.director->calls()) {
      CHECK(sinceLast >= 60 * 5 - 1);
      sinceLast = 0;
      ++calls;
      left = left || call.pan < -0.2F;
      right = right || call.pan > 0.2F;
      CHECK(call.gain > 0.0F);
      CHECK(call.gain <= 1.0F);
    }
  }
  CHECK(calls > 60);
  CHECK(calls <= 120);
  CHECK(left);
  CHECK(right);
}

TEST_CASE("each animal keeps its hours") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.run(120.0);
  CHECK(rig.called("bird"));
  CHECK_FALSE(rig.called("owl"));
  CHECK_FALSE(rig.called("frog"));
  rig.calls.clear();
  rig.moment.hour = AmbienceHour::Night;
  rig.run(120.0);
  CHECK_FALSE(rig.called("bird"));
  CHECK(rig.called("owl"));
  CHECK_FALSE(rig.called("frog"));
}

TEST_CASE("rain hushes the birds and brings the frogs, a storm hushes them all") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.moment.rain = 0.6F;
  rig.run(120.0);
  CHECK_FALSE(rig.called("bird"));
  CHECK(rig.called("frog"));
  rig.calls.clear();
  rig.moment.storm = 1.0F;
  rig.run(120.0);
  CHECK(rig.calls.empty());
}

TEST_CASE("no animal starts in a dialogue or a battle, nor where a map wants none") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.moment.scene = AmbienceScene::Talk;
  rig.run(120.0);
  rig.moment.scene = AmbienceScene::Battle;
  rig.run(120.0);
  CHECK(rig.calls.empty());
  rig.moment.scene = AmbienceScene::Field;
  rig.moment.rain = 0.6F;
  rig.enter("town");
  rig.run(120.0);
  CHECK(rig.calls.empty());
}

TEST_CASE("an animal of a place calls from there and only near it") {
  AmbienceRig rig;
  rig.enter("yard", "bed: none, animals: [], sources: [{sound: nest, at: [500, 0], radius: 300}]");
  rig.run(60.0);
  CHECK(rig.calls.empty());
  rig.moment.listener = {350.0F, 0.0F};
  rig.run(60.0);
  REQUIRE_FALSE(rig.calls.empty());
  for (const AmbienceCall& call : rig.calls) {
    CHECK(call.pan > 0.3F);
    CHECK(call.gain == doctest::Approx(0.5F));
  }
}

TEST_CASE("an animal of a place calls only while the sprite it follows is shown") {
  AmbienceRig rig;
  bool there = false;
  rig.moment.shown = [&](std::size_t sprite) { return sprite == 2 && there; };
  rig.enter("yard", "bed: none, animals: [], sources: [{sound: nest, at: [0, 0], radius: 300, "
                    "object: 2}]");
  rig.run(60.0);
  CHECK(rig.calls.empty());
  there = true;
  rig.run(60.0);
  CHECK_FALSE(rig.calls.empty());
}

TEST_CASE("the same seed gives the same calls and another gives others") {
  AmbienceDice one{1};
  AmbienceDice same{1};
  AmbienceDice other{2};
  bool differs = false;
  for (int i = 0; i < 20; ++i) {
    const float unit = one.unit();
    CHECK(unit >= 0.0F);
    CHECK(unit < 1.0F);
    CHECK(unit == same.unit());
    differs = differs || unit != other.unit();
  }
  CHECK(differs);
}
