#include <MapFacings.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <optional>
#include <string_view>

using dwe::render::MapFacings;
using dwe::render::turnedTowards;

namespace {

constexpr double Settled = 2.0;

struct Vane {
  std::optional<double> target;
  MapFacings facings;
  bool inView = true;

  Vane() {
    facings.setSource([this](std::string_view) { return target; });
  }
  [[nodiscard]] double degrees() const { return facings.turns("vane") * 360.0; }
  void run(double seconds) {
    constexpr int Rate = 60;
    for (int frame = 0; frame < static_cast<int>(seconds * Rate); ++frame) {
      facings.view("vane", inView);
      facings.update(1.0 / Rate);
    }
  }
};

} // namespace

TEST_CASE("a turn takes the short way, goes a little too far and comes back") {
  CHECK(turnedTowards(315.0, 45.0, 0.0) == doctest::Approx(315.0));
  CHECK(turnedTowards(315.0, 45.0, 0.2) > 315.0);
  CHECK(turnedTowards(45.0, 315.0, 0.2) < 45.0);
  CHECK(turnedTowards(45.0, 315.0, Settled) == 315.0);
  double farthest = 0.0;
  for (double seconds = 0.0; seconds < Settled; seconds += 0.01) {
    farthest = std::max(farthest, turnedTowards(10.0, 100.0, seconds));
  }
  CHECK(farthest > 103.0);
  CHECK(farthest < 118.0);
  CHECK(turnedTowards(10.0, 100.0, 1.5) == doctest::Approx(100.0).epsilon(0.03));
}

TEST_CASE("a piece first seen already faces its place, and later turns from where it was") {
  Vane vane;
  vane.target = 90.0;
  vane.facings.show("vane", 0.05);
  vane.run(0.1);
  CHECK(vane.degrees() == doctest::Approx(90.0));

  vane.facings.hide();
  CHECK_FALSE(vane.facings.shown("vane"));
  vane.target = 180.0;
  vane.run(Settled);
  vane.facings.show("vane", 0.05);
  CHECK(vane.facings.shown("vane"));
  CHECK(vane.degrees() == doctest::Approx(90.0));
  vane.run(1.3);
  CHECK(vane.degrees() > 95.0);
  CHECK(vane.degrees() < 175.0);
  vane.run(Settled);
  CHECK(vane.degrees() == doctest::Approx(180.0));
}

TEST_CASE("a piece waits to be in view before it turns") {
  Vane vane;
  vane.target = 90.0;
  vane.facings.show("vane", 0.05);
  vane.run(0.1);
  vane.target = 180.0;
  vane.inView = false;
  vane.run(5.0);
  CHECK(vane.degrees() == doctest::Approx(90.0));
  vane.inView = true;
  vane.run(0.9);
  CHECK(vane.degrees() == doctest::Approx(90.0));
  vane.run(0.5);
  CHECK(vane.degrees() > 95.0);
  vane.inView = false;
  vane.run(Settled);
  CHECK(vane.degrees() == doctest::Approx(180.0));
}

TEST_CASE("with nothing to face a piece goes round, and stays when nothing may move") {
  Vane vane;
  vane.facings.show("vane", 0.1);
  vane.run(1.0);
  CHECK(vane.degrees() == doctest::Approx(36.0));
  vane.facings.update(std::nullopt);
  CHECK(vane.degrees() == doctest::Approx(36.0));
  vane.target = 270.0;
  vane.facings.update(std::nullopt);
  CHECK(vane.degrees() == doctest::Approx(270.0));
}
