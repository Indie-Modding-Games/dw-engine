#include <CoreMath.hpp>
#include <MapLayers.hpp>

#include <doctest/doctest.h>
#include <map/MapLayeredLight.hpp>
#include <map/MapLayeredMotion.hpp>
#include <map/MapLayeredPoints.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <set>
#include <span>
#include <vector>

using dwe::assets::MapLampLight;
using dwe::assets::MapPiece;
using dwe::assets::MapPieceMove;
using dwe::assets::MapPlane;
using dwe::assets::MapPointKind;
using dwe::assets::MapPoints;
using namespace dwe::render;

namespace {

MapPiece leaf(MapPieceMove move) {
  return {.picture = {},
          .position = {100.0F, 50.0F},
          .size = {20.0F, 40.0F},
          .move = move,
          .pivot = {110.0F, 90.0F},
          .amount = {3.0F, 0.0F},
          .speed = 0.35F,
          .phase = 0.2F};
}

} // namespace

TEST_CASE("a swaying piece holds on to its root and bends more towards its tip") {
  const MapPiece fern = leaf(MapPieceMove::Sway);
  float farthest = 0.0F;
  for (int step = 0; step < 200; ++step) {
    const double seconds = step * 0.13;
    CHECK(movedPixel(fern, fern.pivot, seconds) == fern.pivot);
    const float tip = movedPixel(fern, {110.0F, 50.0F}, seconds).x - 110.0F;
    farthest = std::max(farthest, std::abs(tip));
  }
  CHECK(farthest > 1.0F);
  CHECK(farthest <= reachOf(fern));
}

TEST_CASE("a hanging piece turns about its pivot and never leaves its reach") {
  const MapPiece lamp = leaf(MapPieceMove::Swing);
  const glm::vec2 corner{100.0F, 50.0F};
  for (int step = 0; step < 200; ++step) {
    const glm::vec2 now = movedPixel(lamp, corner, step * 0.21);
    CHECK(glm::distance(now, lamp.pivot) ==
          doctest::Approx(glm::distance(corner, lamp.pivot)).epsilon(0.001));
    CHECK(glm::distance(now, corner) < 3.0F);
  }
}

TEST_CASE("what moves is in the same place whatever the frames before it were") {
  // The place comes from the seconds alone, so 30, 60 and 144 frames a second show the same.
  for (const MapPieceMove move : {MapPieceMove::Swing, MapPieceMove::Sway, MapPieceMove::Spin,
                                  MapPieceMove::Bob, MapPieceMove::Drift}) {
    const MapPiece piece = leaf(move);
    std::array<glm::vec2, 3> places{};
    for (std::size_t rate = 0; rate < places.size(); ++rate) {
      constexpr std::array<int, 3> Rates{30, 60, 144};
      double seconds = 0.0;
      for (int frame = 0; frame < Rates[rate] * 20; ++frame) {
        seconds += 1.0 / Rates[rate];
      }
      places[rate] = movedPixel(piece, piece.position, seconds);
    }
    CHECK(glm::distance(places[0], places[1]) < 0.001F);
    CHECK(glm::distance(places[0], places[2]) < 0.001F);
  }
}

TEST_CASE("a turning piece goes through its frames and round to the first") {
  MapPiece wheel = leaf(MapPieceMove::Turn);
  wheel.frames = 4;
  wheel.speed = 0.5F;
  wheel.phase = 0.0F;
  CHECK(turnFrame(wheel, 0.0).frame == 0);
  const TurnFrame last = turnFrame(wheel, 1.75);
  CHECK(last.frame == 3);
  CHECK(last.next == 0);
  CHECK(last.nextOpacity == doctest::Approx(0.5F));
  wheel.speed = 0.0F;
  CHECK(turnFrame(wheel, 100.0).nextOpacity == 0.0F);
}

TEST_CASE("a piece that rests comes back after another while and at another place each time") {
  MapPiece bat = leaf(MapPieceMove::Turn);
  bat.frames = 8;
  bat.speed = 0.5F;
  bat.amount = {30.0F, 0.0F};
  bat.rest = {3.0F, 9.0F};
  bat.roam = {40.0F, 20.0F};
  std::vector<double> gaps;
  std::set<float> starts;
  double left = 0.0;
  bool there = false;
  for (int step = 0; step < 20000; ++step) {
    const double seconds = step * 0.02;
    const bool now = roundOf(bat, seconds).age >= 0.0;
    const float x = movedPixel(bat, bat.position, seconds).x;
    if (now) {
      CHECK(std::abs(x - bat.position.x) <= reachOf(bat));
    }
    if (now && !there && left > 0.0) {
      gaps.push_back(seconds - left);
      starts.insert(std::round(x));
    }
    left = there && !now ? seconds : left;
    there = now;
  }
  REQUIRE(gaps.size() > 20);
  CHECK(std::ranges::min(gaps) >= 2.9);
  CHECK(std::ranges::max(gaps) <= 9.1);
  CHECK(std::ranges::max(gaps) - std::ranges::min(gaps) > 2.0);
  CHECK(starts.size() > 10);
}

TEST_CASE("a piece of the night is there as far as it is night, and not in a map at rest") {
  using Hours = dwe::assets::PerHour<float>;
  MapPiece moths = leaf(MapPieceMove::Turn);
  CHECK(presenceOf(moths, Hours{1.0F, 0.0F, 0.0F}, 1.0, false) == 1.0F);
  moths.hours = {false, false, true};
  CHECK(presenceOf(moths, Hours{1.0F, 0.0F, 0.0F}, 1.0, true) == 0.0F);
  CHECK(presenceOf(moths, Hours{0.0F, 0.75F, 0.25F}, 1.0, true) == 0.25F);
  CHECK(presenceOf(moths, Hours{0.0F, 0.0F, 1.0F}, 1.0, false) == 0.0F);
  moths.move = MapPieceMove::Still;
  CHECK(presenceOf(moths, Hours{0.0F, 0.0F, 1.0F}, 1.0, false) == 1.0F);
}

TEST_CASE("a piece that faces a place shows one direction alone, the nearest") {
  MapPiece vane = leaf(MapPieceMove::Turn);
  vane.frames = 8;
  CHECK(facingFrame(vane, 0.0).frame == 0);
  CHECK(facingFrame(vane, 0.18).frame == 1);
  CHECK(facingFrame(vane, 0.19).frame == 2);
  CHECK(facingFrame(vane, 0.95).frame == 0);
  CHECK(facingFrame(vane, 0.18).nextOpacity == 0.0F);
}

TEST_CASE("a lamp that does not flicker keeps the level of its picture") {
  MapLampLight lamp{.id = {}, .picture = {}, .flicker = 0.0F, .speed = 2.0F};
  CHECK(lampLevel(lamp, 0, 12.3) == 1.0F);
  lamp.flicker = 0.1F;
  for (int step = 0; step < 100; ++step) {
    CHECK(lampLevel(lamp, 0, step * 0.17) == doctest::Approx(1.0F).epsilon(0.101));
  }
}

TEST_CASE(
    "a lamp apart from the pictures is added whole, and one they have in only by its change") {
  MapLampLight lamp{.id = {}, .picture = {}};
  CHECK(lampChange(lamp, 1.0F, 1.3F) == 0.0F);
  CHECK(lampChange(lamp, 0.0F, 1.3F) == -1.3F);
  lamp.apart = true;
  CHECK(lampChange(lamp, 1.0F, 1.3F) == 1.3F);
  CHECK(lampChange(lamp, 0.0F, 1.3F) == 0.0F);
}

TEST_CASE("a lamp comes in the evening when it is stronger at night than by day") {
  MapLampLight lamp{.id = {}, .picture = {}};
  CHECK_FALSE(comesInTheEvening(lamp));
  lamp.strength = {0.9F, 0.66F, 1.0F};
  CHECK(comesInTheEvening(lamp));
  // Out, nothing is left of what the pictures have of it; lit, it has the night's strength.
  EveningLamp evening = eveningLamp(lamp, 1.0F, 0.66F);
  CHECK(0.66F + evening.out == doctest::Approx(0.4F * 0.66F));
  CHECK(0.66F + evening.out + evening.lit == doctest::Approx(1.0F));
  lamp.apart = true;
  evening = eveningLamp(lamp, 1.0F, 0.66F);
  CHECK(evening.out == 0.0F);
  CHECK(evening.lit == 1.0F);
}

TEST_CASE("without the light of the moment the evening lights nothing") {
  LayeredPush push;
  MapLayeredLight{}.apply(
      push, dwe::render::MapDayLight{.tint = {0.9F, 1.0F, 1.1F}, .evening = 0.5F}, 1.0);
  CHECK(push.evening == 0.5F);
  CHECK(push.tint[0] == 0.9F);
  MapLayeredLight{}.apply(push, std::span<const double>{}, 1.0);
  CHECK(push.evening == 0.0F);
  CHECK(push.tint == LayeredPush{}.tint);
}

TEST_CASE("a map without lamps keeps none of the map before") {
  LayeredPush push;
  push.lampChange.fill(1.0F);
  MapLayeredLight{}.apply(push, std::span<const double>{}, 1.0);
  CHECK(std::ranges::all_of(push.lampChange, [](float change) { return change == 0.0F; }));
}

TEST_CASE("a plane that repeats drifts for ever without a jump") {
  const MapPlane mist{.picture = {}, .drift = {12.0F, 0.0F}, .repeat = true};
  const glm::vec2 size{300.0F, 100.0F};
  const glm::vec2 map{1024.0F, 768.0F};
  CHECK(driftOf(mist, size, map, 0.0) == glm::vec2{0.0F});
  // One width further it is in its first place again.
  CHECK(driftOf(mist, size, map, 25.0).x == doctest::Approx(0.0F));
  for (int step = 0; step < 400; ++step) {
    const float gone =
        driftOf(mist, size, map, (step + 1) * 0.1).x - driftOf(mist, size, map, step * 0.1).x;
    // A whole picture less is the same picture.
    CHECK((std::abs(gone - 1.2F) < 0.01F || std::abs(gone - 1.2F + 300.0F) < 0.01F));
  }
}

TEST_CASE("only a plane that repeats may be read beside its picture") {
  MapPlane mist{.picture = {}, .repeat = true};
  const glm::vec4 endless = readPart(mist);
  CHECK(endless.x < -1000.0F);
  CHECK(endless.z > 1000.0F);
  CHECK(endless.y == 0.0F);
  CHECK(endless.w == 1.0F);
  mist.repeat = false;
  CHECK(readPart(mist) == glm::vec4{0.0F, 0.0F, 1.0F, 1.0F});
}

TEST_CASE("the rows of a plane with a horizon go slower the nearer they are to it") {
  MapPlane clouds{.picture = {}, .drift = {5.0F, 0.0F}, .repeat = true};
  CHECK(rowWidth(clouds, 0.0F, 200.0F, 150.0F) == 1.0F);
  clouds.horizon = 250.0F;
  CHECK(rowWidth(clouds, 0.0F, 200.0F, 0.0F) == 1.0F);
  CHECK(rowWidth(clouds, 0.0F, 200.0F, 200.0F) == doctest::Approx(0.2F));
  // A sea of clouds under the horizon is nearest at its last row.
  clouds.horizon = -100.0F;
  CHECK(rowWidth(clouds, 0.0F, 300.0F, 300.0F) == 1.0F);
  CHECK(rowWidth(clouds, 0.0F, 300.0F, 0.0F) == doctest::Approx(0.25F));
}

TEST_CASE("loose points stay by their box and come and go") {
  const MapPoints leaves{.kind = MapPointKind::Leaves,
                         .position = {200.0F, 100.0F},
                         .size = {300.0F, 200.0F},
                         .count = 8};
  for (int index = 0; index < leaves.count; ++index) {
    for (int step = 0; step < 60; ++step) {
      const LayeredPoint point = pointAt(leaves, index, step * 0.7);
      CHECK(point.opacity >= 0.0F);
      CHECK(point.opacity <= 1.0F);
      CHECK(glm::all(glm::greaterThan(point.pixel, glm::vec2{100.0F, 0.0F})));
      CHECK(glm::all(glm::lessThan(point.pixel, glm::vec2{600.0F, 400.0F})));
    }
  }
}

TEST_CASE("the lamps' pictures do not hold what the map's objects bring") {
  MapPiece door = leaf(MapPieceMove::Still);
  std::array lamps{MapLampLight{}, MapLampLight{}};
  CHECK_FALSE(foreignToLamps(door, lamps));
  door.tie.object = 3;
  CHECK(foreignToLamps(door, lamps));
  // Lamps kept apart light whatever is there.
  lamps[1].apart = true;
  CHECK_FALSE(foreignToLamps(door, lamps));
  // What the story brings was not there when the lamps were painted either.
  lamps[1].apart = false;
  door.tie = {.after = 5};
  CHECK(foreignToLamps(door, lamps));
  door.tie = {.before = 5};
  CHECK_FALSE(foreignToLamps(door, lamps));
}
