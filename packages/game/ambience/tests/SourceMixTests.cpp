#include <AmbienceSpace.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "AmbienceRig.hpp"

using namespace dwe::game::ambience;

namespace {

constexpr std::string_view Fall =
    "bed: none, animals: [], sources: [{sound: cascade, at: [500, 300], radius: 400}]";
constexpr std::string_view Row =
    "bed: none, sources: [{sound: waterfall, at: [0, 0], radius: 400}, "
    "{sound: stream, at: [100, 0], radius: 400}, {sound: bell, at: [200, 0], radius: 400}, "
    "{sound: fire, at: [300, 0], radius: 400}]";
constexpr std::string_view Fountain =
    "bed: none, animals: [], sources: [{sound: stream, at: [0, 0], radius: 400, object: 4}]";
constexpr std::string_view Houses =
    "bed: none, animals: [], sources: [{sound: waterfall, at: [0, 0], radius: 400, unless: 4}]";

// The rig on a map with one sprite, 4, that a test shows and hides.
struct SpriteRig : AmbienceRig {
  explicit SpriteRig(bool atFirst) : there{atFirst} {
    moment.shown = [this](std::size_t sprite) { return sprite == 4 && there; };
  }
  // The loudest a file gets in some seconds.
  float loudest(std::string_view file, double seconds) {
    float most = 0.0F;
    for (double at = 0.0; at < seconds; at += FrameSeconds) {
      frame();
      most = std::max(most, gain(file));
    }
    return most;
  }

  bool there;
};

} // namespace

TEST_CASE("a place is louder the nearer the player") {
  const AmbienceMix mix;
  const std::array point{glm::vec2{500.0F, 300.0F}};
  float louder = 1.1F;
  for (float away = 0.0F; away <= 400.0F; away += 25.0F) {
    const PlaceHeard heard = heardFrom(point, 400.0F, {500.0F, 300.0F + away}, mix);
    CHECK(heard.level < louder);
    louder = heard.level;
  }
  CHECK(heardFrom(point, 400.0F, {500.0F, 300.0F}, mix).level == doctest::Approx(1.0F));
  CHECK(heardFrom(point, 400.0F, {500.0F, 500.0F}, mix).level == doctest::Approx(0.5F));
  CHECK(heardFrom(point, 400.0F, {500.0F, 700.0F}, mix).level == 0.0F);
  CHECK(heardFrom(point, 400.0F, {5000.0F, 700.0F}, mix).level == 0.0F);
}

TEST_CASE("a place sounds from its side, softly near it") {
  const AmbienceMix mix;
  const std::array point{glm::vec2{500.0F, 300.0F}};
  CHECK(heardFrom(point, 400.0F, {500.0F, 200.0F}, mix).pan == doctest::Approx(0.0F));
  const float left = heardFrom(point, 400.0F, {800.0F, 300.0F}, mix).pan;
  const float right = heardFrom(point, 400.0F, {200.0F, 300.0F}, mix).pan;
  CHECK(left == doctest::Approx(-right));
  CHECK(right > 0.6F);
  CHECK(right <= mix.side);
  CHECK(std::abs(heardFrom(point, 400.0F, {490.0F, 300.0F}, mix).pan) < 0.1F);
}

TEST_CASE("a line sounds from its nearest point") {
  const std::array shore{glm::vec2{0.0F, 0.0F}, glm::vec2{100.0F, 0.0F}, glm::vec2{100.0F, 100.0F}};
  CHECK(nearestPoint(shore, {40.0F, 30.0F}) == glm::vec2{40.0F, 0.0F});
  CHECK(nearestPoint(shore, {-50.0F, 10.0F}) == glm::vec2{0.0F, 0.0F});
  CHECK(nearestPoint(shore, {150.0F, 70.0F}) == glm::vec2{100.0F, 70.0F});
}

TEST_CASE("walking up to a place raises its loop without a jump") {
  AmbienceRig rig;
  rig.moment.listener = {500.0F, 720.0F};
  rig.enter("fall", Fall);
  rig.run(1.0);
  CHECK(rig.director->loops().empty());
  float before = 0.0F;
  float mostStep = 0.0F;
  while (rig.moment.listener.y > 300.0F) {
    rig.moment.listener.y -= 2.0F;
    rig.frame();
    const float now = rig.gain("sound/waterfall");
    CHECK(now >= before);
    mostStep = std::max(mostStep, now - before);
    before = now;
  }
  rig.run(1.0);
  CHECK(rig.gain("sound/waterfall") == doctest::Approx(1.0F));
  CHECK(mostStep < 0.02F);
}

TEST_CASE("a player who jumps across the map hears no jump") {
  AmbienceRig rig;
  rig.moment.listener = {500.0F, 300.0F};
  rig.enter("fall", Fall);
  rig.run(3.0);
  rig.moment.listener = {100.0F, 300.0F};
  float before = rig.gain("sound/waterfall");
  for (int frame = 0; frame < 60; ++frame) {
    rig.frame();
    const float now = rig.gain("sound/waterfall");
    CHECK(before - now < 0.1F);
    before = now;
  }
  CHECK(before == 0.0F);
}

TEST_CASE("a place the player jumps past crosses from one side to the other little by little") {
  AmbienceRig rig;
  rig.moment.listener = {300.0F, 300.0F};
  rig.enter("fall", Fall);
  rig.run(3.0);
  const auto side = [&rig] {
    const AmbienceLoop* loop = rig.loop("sound/waterfall");
    REQUIRE(loop != nullptr);
    return loop->pan;
  };
  float before = side();
  CHECK(before > 0.3F);
  rig.moment.listener = {700.0F, 300.0F};
  for (int frame = 0; frame < 120; ++frame) {
    rig.frame();
    CHECK(std::abs(side() - before) < 0.15F);
    before = side();
  }
  CHECK(before < -0.3F);
}

TEST_CASE("only the three nearest places sound, and the turns change by fades") {
  AmbienceRig rig;
  rig.moment.listener = {0.0F, 0.0F};
  rig.enter("row", Row);
  rig.run(4.0);
  CHECK(rig.director->loops().size() == 3);
  CHECK(rig.loop("sound/fire") == nullptr);
  rig.moment.listener = {300.0F, 0.0F};
  float before = rig.gain("sound/waterfall");
  bool together = false;
  for (int frame = 0; frame < 300; ++frame) {
    rig.frame();
    CHECK(rig.director->loops().size() <= 3);
    const float now = rig.gain("sound/waterfall");
    CHECK(before - now < 0.1F);
    before = now;
    together = together || (now > 0.0F && rig.loop("sound/fire") != nullptr);
  }
  CHECK_FALSE(together);
  CHECK(rig.loop("sound/waterfall") == nullptr);
  CHECK(rig.gain("sound/fire") == doctest::Approx(1.0F));
}

TEST_CASE("a place hardly louder does not take another's turn") {
  AmbienceRig rig;
  rig.moment.listener = {145.0F, 0.0F};
  rig.enter("row", Row);
  rig.run(4.0);
  REQUIRE(rig.loop("sound/waterfall") != nullptr);
  REQUIRE(rig.loop("sound/fire") == nullptr);
  rig.moment.listener = {155.0F, 0.0F};
  rig.run(4.0);
  CHECK(rig.loop("sound/waterfall") != nullptr);
  CHECK(rig.loop("sound/fire") == nullptr);
}

TEST_CASE("a waterfall two maps share goes on as the same voice") {
  AmbienceRig rig;
  rig.moment.listener = {500.0F, 300.0F};
  rig.enter("fall", Fall);
  rig.run(3.0);
  const std::uint32_t id = rig.loop("sound/waterfall")->id;
  rig.enter("fall2", Fall);
  rig.run(1.0);
  REQUIRE(rig.loop("sound/waterfall") != nullptr);
  CHECK(rig.loop("sound/waterfall")->id == id);
  CHECK(rig.gain("sound/waterfall") == doctest::Approx(1.0F));
}

TEST_CASE("a place sounds only in its hours") {
  AmbienceRig rig;
  rig.enter("camp", "bed: none, sources: [{sound: fire, at: [0, 0], radius: 100, hours: [night]}]");
  rig.run(3.0);
  CHECK(rig.loop("sound/fire") == nullptr);
  CHECK_FALSE(rig.asked.contains("sound/fire"));
  rig.moment.hour = AmbienceHour::Night;
  rig.run(14.0);
  CHECK(rig.gain("sound/fire") == doctest::Approx(1.0F));
}

TEST_CASE("a place whose clip is missing leaves its turn to the next") {
  AmbienceRig rig;
  rig.missing.insert("sound/waterfall");
  rig.enter("row", Row);
  rig.run(4.0);
  CHECK(rig.loop("sound/waterfall") == nullptr);
  CHECK(rig.loop("sound/fire") != nullptr);
}

TEST_CASE("a place sounds while the sprite it follows is shown, with a short fade") {
  SpriteRig rig{false};
  rig.enter("plaza", Fountain);
  CHECK(rig.loudest("sound/stream", 3.0) == 0.0F);
  CHECK_FALSE(rig.asked.contains("sound/stream"));
  rig.there = true;
  rig.run(0.25);
  CHECK(rig.gain("sound/stream") > 0.1F);
  CHECK(rig.gain("sound/stream") < 0.6F);
  rig.run(0.35);
  CHECK(rig.gain("sound/stream") == doctest::Approx(1.0F));
  rig.there = false;
  rig.run(0.25);
  CHECK(rig.gain("sound/stream") == doctest::Approx(0.5F).epsilon(0.1));
  rig.run(0.35);
  CHECK(rig.loop("sound/stream") == nullptr);
}

TEST_CASE("a place sounds until the sprite it goes without appears") {
  SpriteRig rig{false};
  rig.enter("houses", Houses);
  rig.run(3.0);
  CHECK(rig.gain("sound/waterfall") == doctest::Approx(1.0F));
  rig.there = true;
  rig.run(0.6);
  CHECK(rig.loop("sound/waterfall") == nullptr);
  rig.there = false;
  rig.run(0.6);
  CHECK(rig.gain("sound/waterfall") == doctest::Approx(1.0F));
}

TEST_CASE("what the story turns off on entering a map is never heard") {
  SpriteRig rig{true};
  rig.enter("plaza", Fountain);
  rig.run(0.2);
  rig.there = false;
  CHECK(rig.loudest("sound/stream", 3.0) == 0.0F);
  rig.there = true;
  rig.enter("houses", Houses);
  CHECK(rig.loudest("sound/waterfall", 3.0) == 0.0F);
}

TEST_CASE("a place that follows a sprite goes on between two maps that share it") {
  SpriteRig rig{true};
  rig.enter("plaza", Fountain);
  rig.run(3.0);
  const std::uint32_t id = rig.loop("sound/stream")->id;
  rig.enter("plaza2", Fountain);
  rig.run(0.1);
  REQUIRE(rig.loop("sound/stream") != nullptr);
  CHECK(rig.loop("sound/stream")->id == id);
  CHECK(rig.gain("sound/stream") == doctest::Approx(1.0F));
}
