#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

#include "story/props/LedgeFall.hpp"

namespace {

using dwe::app::LedgeFall;
using dwe::app::LedgeParts;
using dwe::app::LedgePlace;

constexpr float LedgeStep = 1.0F / 60.0F;

LedgePlace somewhere() {
  LedgePlace place;
  for (std::size_t i = 0; i < place.crack.size(); ++i) {
    place.crack.at(i) = {100.0F * static_cast<float>(i), 0.0F, 0.0F};
    place.rim.at(i) = {100.0F * static_cast<float>(i), 0.0F, 400.0F};
  }
  return place;
}

void run(LedgeFall& fall, float seconds) {
  for (float gone = 0.0F; gone < seconds; gone += LedgeStep) {
    fall.advance(LedgeStep);
  }
}

} // namespace

TEST_CASE("the ledge trembles whole and cracks, and the part of the player waits") {
  LedgeFall fall{1};
  CHECK_FALSE(fall.active());
  fall.tremble(somewhere());
  run(fall, 0.5F);
  CHECK(fall.active());
  CHECK_FALSE(fall.broken());
  CHECK(fall.part(0).down == 0.0F);
  CHECK_FALSE(fall.rubble().takeDust().empty());
  CHECK(fall.rubble().takeDust().empty());
  run(fall, 0.6F);
  CHECK(fall.broken());
  CHECK(fall.part(0).down == 0.0F);
  CHECK(fall.part(0).turn != 0.0F);
  CHECK(fall.part(1).down > 0.0F);
  CHECK_FALSE(fall.rubble().stones().empty());
}

TEST_CASE("the parts of the ledge fall faster and faster") {
  LedgeFall fall{1};
  fall.tremble(somewhere());
  run(fall, 1.1F);
  fall.fall();
  std::array<float, LedgeParts> down{};
  for (std::size_t part = 0; part < LedgeParts; ++part) {
    down.at(part) = fall.part(part).down;
  }
  std::array<float, LedgeParts> step{};
  for (int tenth = 0; tenth < 8; ++tenth) {
    run(fall, 0.1F);
    for (std::size_t part = 0; part < LedgeParts; ++part) {
      const float now = fall.part(part).down;
      CHECK(now - down.at(part) > step.at(part));
      step.at(part) = now - down.at(part);
      down.at(part) = now;
    }
  }
  CHECK(fall.shake().y < 0.0F);
}

TEST_CASE("the ledge that is told to fall without a tremor does nothing") {
  LedgeFall fall{1};
  fall.fall();
  run(fall, 0.2F);
  CHECK_FALSE(fall.active());
  CHECK(fall.shake() == glm::vec2{0.0F});
}

TEST_CASE("the two land in dust, once, and the scene is over") {
  constexpr std::array<glm::vec3, 2> Feet{{{0.0F, 0.0F, 0.0F}, {300.0F, 0.0F, 0.0F}}};
  LedgeFall fall{1};
  fall.land(0.5F, Feet);
  CHECK(fall.landingFloor() == std::optional{0.0F});
  run(fall, 0.4F);
  CHECK(fall.rubble().takeDust().empty());
  CHECK(fall.shake() == glm::vec2{0.0F});
  run(fall, 0.15F);
  CHECK(fall.rubble().takeDust().size() >= Feet.size());
  CHECK(std::abs(fall.shake().y) > 0.0F);
  CHECK_FALSE(std::ranges::any_of(fall.rubble().stones(),
                                  [](const auto& stone) { return stone.place.y < 0.0F; }));
  run(fall, 2.0F);
  CHECK_FALSE(fall.active());
  CHECK(fall.rubble().stones().empty());
}
