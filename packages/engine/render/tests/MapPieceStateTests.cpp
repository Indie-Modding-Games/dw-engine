#include <CoreMath.hpp>
#include <MapLayers.hpp>

#include <doctest/doctest.h>
#include <map/MapPieceState.hpp>

using dwe::assets::MapPiece;
using namespace dwe::render;

namespace {

void run(MapPieceState& state, const MapPiece& piece, double seconds, int rate, glm::vec2 player,
         bool on) {
  for (int frame = 0; frame < static_cast<int>(seconds * rate); ++frame) {
    state.update(piece, 1.0 / rate, player, on);
  }
}

} // namespace

TEST_CASE("a wheel the story stops slows down, stays as it is and goes on from there") {
  const MapPiece wheel;
  MapPieceState state;
  run(state, wheel, 2.0, 60, {}, true);
  CHECK(state.seconds == doctest::Approx(2.0));
  run(state, wheel, 3.0, 60, {}, false);
  const double stopped = state.seconds;
  CHECK(stopped > 2.0);
  CHECK(stopped < 3.0);
  run(state, wheel, 5.0, 60, {}, false);
  CHECK(state.seconds == doctest::Approx(stopped));
  run(state, wheel, 1.0, 60, {}, true);
  CHECK(state.seconds > stopped);
}

TEST_CASE("a shy piece goes away from the player and comes back when they leave") {
  MapPiece fish;
  fish.position = {100.0F, 100.0F};
  fish.size = {10.0F, 10.0F};
  fish.shy = 40.0F;
  MapPieceState state;
  const glm::vec2 near{85.0F, 105.0F};
  run(state, fish, 0.2, 60, {0.0F, 105.0F}, true);
  CHECK(state.moved(fish) == glm::vec2{0.0F});
  run(state, fish, 1.0, 60, near, true);
  CHECK(state.gone == 1.0F);
  CHECK(state.moved(fish).x == doctest::Approx(40.0F));
  CHECK(state.moved(fish).y == doctest::Approx(0.0F));
  run(state, fish, 5.0, 60, {0.0F, 105.0F}, true);
  CHECK(state.gone == 0.0F);
}

TEST_CASE("a shy piece goes as far at any frame rate, and stays put while the game is paused") {
  MapPiece fish;
  fish.shy = 40.0F;
  MapPieceState slow;
  MapPieceState fast;
  run(slow, fish, 0.2, 30, {5.0F, 0.0F}, true);
  run(fast, fish, 0.2, 240, {5.0F, 0.0F}, true);
  CHECK(slow.gone == doctest::Approx(fast.gone));
  const MapPieceState before = slow;
  slow.update(fish, 0.0, {5.0F, 0.0F}, true);
  CHECK(slow.gone == before.gone);
  CHECK(slow.seconds == before.seconds);
}
