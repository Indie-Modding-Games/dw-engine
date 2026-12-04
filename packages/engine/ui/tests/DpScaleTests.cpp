#include <dwe/ui/ui.hpp>

#include <doctest/doctest.h>

#include <limits>

#include "document/DpScale.hpp"

namespace dwe::ui {
namespace {

TEST_CASE("a window of 4:3 and wider keeps the 960 x 720 design") {
  CHECK(dpRatioFor(960, 720, 1.0F) == doctest::Approx(1.0F));
  CHECK(dpRatioFor(1920, 1440, 1.0F) == doctest::Approx(2.0F));
  CHECK(dpRatioFor(1920, 1080, 1.0F) == doctest::Approx(1.5F));
  CHECK(dpRatioFor(960, 720, 2.0F) == doctest::Approx(2.0F));
}

TEST_CASE("a window narrower than 4:3 widens the design up to 1280 dp") {
  CHECK(dpRatioFor(720, 720, 1.0F) == doctest::Approx(0.75F * 0.75F));
  CHECK(dpRatioFor(1280, 1280, 1.0F) == doctest::Approx(1.0F));
  CHECK(dpRatioFor(360, 720, 1.0F) == doctest::Approx(MinDpRatio));
  CHECK(dpRatioFor(360, 720, 2.0F) == doctest::Approx(2.0F * MinDpRatio));
}

TEST_CASE("the scale option is kept in its range and a value that is not a number is refused") {
  CHECK(validScale(1.25F) == doctest::Approx(1.25F));
  CHECK(validScale(10.0F) == doctest::Approx(Ui::MaxScale));
  CHECK(validScale(0.1F) == doctest::Approx(Ui::MinScale));
  CHECK_FALSE(validScale(std::numeric_limits<float>::quiet_NaN()).has_value());
  CHECK_FALSE(validScale(std::numeric_limits<float>::infinity()).has_value());
}

} // namespace
} // namespace dwe::ui
