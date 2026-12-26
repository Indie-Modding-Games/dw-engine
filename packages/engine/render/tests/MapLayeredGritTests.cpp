#include <doctest/doctest.h>
#include <map/MapLayeredGrit.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

using dwe::assets::Image;
using dwe::assets::MapCover;
using dwe::assets::MapGrit;
using dwe::assets::MapGritKind;
using dwe::render::addGrit;
using dwe::render::LayeredPoint;
using dwe::render::MapFarClip;
using dwe::render::wallDepth;

namespace {

std::vector<LayeredPoint> fallenOf(const MapGrit& grit, double seconds) {
  std::vector<LayeredPoint> points;
  addGrit(points, grit, seconds);
  return points;
}

const MapGrit Curtain{.kind = MapGritKind::Sand, .from = {412.0F, 233.0F}, .falls = 120.0F};
const MapGrit Stones{.kind = MapGritKind::Pebbles, .from = {120.0F, 340.0F}, .falls = 90.0F};

} // namespace

TEST_CASE("grit falls from its crack to where it lands, and no farther") {
  for (const MapGrit& grit : {Curtain, Stones}) {
    float lowest = 0.0F;
    std::size_t most = 0;
    for (int step = 0; step < 6000; ++step) {
      const auto points = fallenOf(grit, step * 0.05);
      most = std::max(most, points.size());
      for (const LayeredPoint& point : points) {
        const glm::vec2 gone = point.pixel - grit.from;
        lowest = std::max(lowest, gone.y);
        CHECK(gone.y >= 0.0F);
        CHECK(gone.y <= grit.falls + 0.01F);
        CHECK(std::abs(gone.x) <= grit.width + 7.0F);
        CHECK(point.opacity >= 0.0F);
        CHECK(point.opacity <= 1.0F);
      }
    }
    CHECK(lowest > grit.falls * 0.9F);
    CHECK(most <= (grit.kind == MapGritKind::Sand ? 120U : 3U));
    CHECK(most >= (grit.kind == MapGritKind::Sand ? 15U : 2U));
  }
}

TEST_CASE("the pauses between two falls are long and never the same") {
  constexpr double Step = 0.02;
  for (const MapGrit& grit : {Curtain, Stones}) {
    std::vector<double> pauses;
    double quiet = 0.0;
    bool started = false;
    for (int step = 0; step < 50000; ++step) {
      if (fallenOf(grit, step * Step).empty()) {
        quiet += Step;
        continue;
      }
      // A gap between two stones of the same fall is no pause.
      if (started && quiet > 2.0) {
        pauses.push_back(quiet);
      }
      started = true;
      quiet = 0.0;
    }
    REQUIRE(pauses.size() > 20);
    CHECK(std::ranges::min(pauses) >= 9.9);
    CHECK(std::ranges::max(pauses) <= 29.0);
    CHECK(std::ranges::max(pauses) - std::ranges::min(pauses) > 5.0);
  }
}

TEST_CASE("grit is before the wall it falls along, and behind what is far in front") {
  constexpr std::uint32_t Side = 8;
  Image cover{.width = Side, .height = Side, .pixels = std::vector<std::byte>(Side * Side * 4)};
  const auto put = [&](std::uint32_t y, int depth, int covers) {
    const std::size_t at = ((std::size_t{y} * Side) + 4) * 4;
    cover.pixels[at] = static_cast<std::byte>(depth);
    cover.pixels[at + 3] = static_cast<std::byte>(covers);
  };
  const MapGrit grit{.from = {4.5F, 0.0F}, .falls = 7.0F};
  const MapCover depths{.picture = "cover", .near = 1000.0F, .far = 3550.0F};
  const auto depthOf = [&] { return wallDepth(grit, depths, cover, {8.0F, 8.0F}); };
  CHECK(depthOf() == MapFarClip);
  put(0, 200, 255);
  CHECK(depthOf() == doctest::Approx(2990.0F));
  put(3, 195, 255);
  CHECK(depthOf() == doctest::Approx(2940.0F));
  put(5, 20, 255);
  put(6, 190, 10);
  CHECK(depthOf() == doctest::Approx(2940.0F));
}
