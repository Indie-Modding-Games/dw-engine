#include <DpScale.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <array>
#include <limits>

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

TEST_CASE("the menus of a monitor grow in half steps and never past the design's fit") {
  struct Window {
    int width;
    int height;
    float ratio;
  };
  constexpr std::array Windows{
      Window{.width = 1280, .height = 720, .ratio = 1.0F},
      Window{.width = 1832, .height = 997, .ratio = 1.0F},
      Window{.width = 1920, .height = 1080, .ratio = 1.0F},
      Window{.width = 1920, .height = 1200, .ratio = 1.0F},
      Window{.width = 2560, .height = 1440, .ratio = 1.5F},
      Window{.width = 3840, .height = 2160, .ratio = 2.0F},
      Window{.width = 1600, .height = 1200, .ratio = 1.0F},
      Window{.width = 1920, .height = 1440, .ratio = 1.5F},
      Window{.width = 2560, .height = 1080, .ratio = 1.0F},
      Window{.width = 3440, .height = 1440, .ratio = 1.5F},
      // Too small for a pixel per dp, or too narrow for its height: what fits.
      Window{.width = 640, .height = 480, .ratio = 2.0F / 3.0F},
      Window{.width = 1280, .height = 1280, .ratio = 1.0F},
      Window{.width = 720, .height = 1440, .ratio = 0.5625F},
  };
  for (const Window& window : Windows) {
    CAPTURE(window.width);
    CAPTURE(window.height);
    CHECK(dpRatioFor(window.width, window.height, 1.0F, UiFit::Monitor) ==
          doctest::Approx(window.ratio));
  }
  CHECK(dpRatioFor(1920, 1080, 0.75F, UiFit::Monitor) == doctest::Approx(0.75F));
  CHECK(dpRatioFor(1920, 1080, 2.0F, UiFit::Monitor) == doctest::Approx(2.0F));
}

TEST_CASE("a phone held sideways and a tablet fill the design") {
  CHECK(dpRatioFor(2400, 1080, 1.0F, UiFit::Design) == doctest::Approx(1.5F));
  CHECK(dpRatioFor(1800, 810, 1.0F, UiFit::Design) == doctest::Approx(1.125F));
  CHECK(dpRatioFor(2048, 1536, 1.0F, UiFit::Design) == doctest::Approx(2048.0F / 960.0F));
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
