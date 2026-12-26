#include <doctest/doctest.h>
#include <map/MapLayeredJets.hpp>

#include <algorithm>
#include <vector>

using dwe::assets::MapJet;
using dwe::render::addJet;
using dwe::render::LayeredPoint;
using dwe::render::reachOf;

namespace {

std::vector<LayeredPoint> waterOf(const MapJet& jet, double seconds) {
  std::vector<LayeredPoint> water;
  addJet(water, jet, seconds);
  return water;
}

const MapJet Tuft{
    .from = {60.0F, 87.0F}, .top = 69.0F, .to = {60.0F, 87.0F}, .lands = {5.0F, 2.5F}};
const MapJet Crown{.from = {86.0F, 70.0F},
                   .top = 54.0F,
                   .lip = glm::vec2{11.0F, 6.0F},
                   .to = {86.0F, 84.0F},
                   .lands = {16.0F, 9.0F}};

} // namespace

TEST_CASE("the water of a jet rises to its top and stays round its ring") {
  for (const MapJet& jet : {Tuft, Crown}) {
    float highest = jet.from.y;
    const float reach = reachOf(jet, jet.from, jet.from);
    for (int step = 0; step < 400; ++step) {
      for (const LayeredPoint& drop : waterOf(jet, 1000.0 + (step * 0.13))) {
        highest = std::min(highest, drop.pixel.y);
        CHECK(drop.opacity >= 0.0F);
        CHECK(drop.opacity <= 1.0F);
        CHECK(glm::distance(drop.pixel, jet.from) <= reach * 1.5F);
        if (drop.hollow > 0.0F) {
          const glm::vec2 out = (drop.pixel - jet.to) / jet.lands;
          CHECK(glm::length(out) <= 1.001F);
        }
      }
    }
    CHECK(highest < jet.top + (0.25F * (jet.from.y - jet.top)));
    // The far side of the rim is seen higher.
    CHECK(highest > jet.top - 2.0F - jet.lip.value_or(glm::vec2{0.0F}).y);
  }
}

TEST_CASE("a jet is the same for everybody at a moment, and another one the next time round") {
  const auto water = waterOf(Crown, 12.5);
  const auto same = waterOf(Crown, 12.5);
  REQUIRE(water.size() == same.size());
  CHECK(std::ranges::equal(water, same, {}, &LayeredPoint::pixel, &LayeredPoint::pixel));
  for (int later = 1; later < 200; ++later) {
    const auto next = waterOf(Crown, 12.5 + (later * 0.1));
    CHECK_FALSE(std::ranges::equal(water, next, {}, &LayeredPoint::pixel, &LayeredPoint::pixel));
  }
}

TEST_CASE("lava has a light of its own, and is duller where it lands") {
  MapJet lava = Tuft;
  lava.lava = true;
  float lowest = 0.0F;
  float dullest = 1.0F;
  float brightest = 0.0F;
  for (int step = 0; step < 400; ++step) {
    for (const LayeredPoint& drop : waterOf(lava, 50.0 + (step * 0.13))) {
      REQUIRE(drop.colour);
      // It only adds: an alpha would darken the bright lava behind.
      CHECK(drop.colour->a == 0.0F);
      CHECK(glm::distance(drop.pixel, lava.from) <= reachOf(lava, lava.from, lava.from) * 1.5F);
      if (drop.hollow <= 0.0F) {
        lowest = std::max(lowest, drop.pixel.y);
        dullest = std::min(dullest, drop.colour->y);
        brightest = std::max(brightest, drop.colour->y);
      }
    }
  }
  CHECK(lowest > lava.from.y);
  CHECK(dullest < 0.2F);
  CHECK(brightest > 0.8F);
}
