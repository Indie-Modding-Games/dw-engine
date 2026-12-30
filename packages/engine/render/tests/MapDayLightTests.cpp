#include <MapDayLight.hpp>

#include <doctest/doctest.h>
#include <map/LampMoments.hpp>
#include <map/MapLayeredLight.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <set>

using dwe::assets::Image;
using dwe::assets::MapLampLight;
using dwe::render::lampMoments;
using dwe::render::LayeredPush;
using dwe::render::MapDayLight;
using dwe::render::mapDayLight;
using dwe::render::MapLayeredLight;
using dwe::render::moonOf;
using dwe::render::TimeOfDaySchedule;

namespace {

constexpr TimeOfDaySchedule Schedule{.dayStart = 6, .duskStart = 16, .nightStart = 20};
constexpr std::size_t LightSide = 256;

MapDayLight at(double hour, std::int64_t day = 3) {
  return mapDayLight(hour, day, Schedule);
}

// Black, with a small white lamp at each place and a wide bright wall at the right.
Image lampsAt(std::initializer_list<glm::uvec2> places) {
  Image picture{.width = LightSide,
                .height = LightSide,
                .pixels = std::vector<std::byte>(LightSide * LightSide * 4)};
  const auto lit = [&](std::size_t x, std::size_t y, std::byte light) {
    std::fill_n(picture.pixels.begin() + static_cast<std::ptrdiff_t>(((y * LightSide) + x) * 4), 3,
                light);
  };
  for (const glm::uvec2 place : places) {
    for (std::size_t y = 0; y < 4; ++y) {
      for (std::size_t x = 0; x < 4; ++x) {
        lit(place.x + x, place.y + y, std::byte{255});
      }
    }
  }
  for (std::size_t y = 0; y < LightSide; ++y) {
    for (std::size_t x = 200; x < LightSide; ++x) {
      lit(x, y, std::byte{180});
    }
  }
  return picture;
}

std::byte momentAt(const Image& moments, glm::uvec2 pixel) {
  const std::size_t scale = LightSide / moments.width;
  return moments.pixels[(((pixel.y / scale) * moments.width) + (pixel.x / scale)) * 4];
}

} // namespace

TEST_CASE("each time of day has its own picture in the middle of it") {
  CHECK(at(12.0).hours == dwe::assets::PerHour<double>{1.0, 0.0, 0.0});
  CHECK(at(18.0).hours == dwe::assets::PerHour<double>{0.0, 1.0, 0.0});
  CHECK(at(0.0).hours == dwe::assets::PerHour<double>{0.0, 0.0, 1.0});
  CHECK(at(12.0).tint == glm::vec3{1.0F});
}

TEST_CASE("the light never jumps, not at the hours the rules turn at nor at midnight") {
  constexpr double Minute = 1.0 / 60.0;
  for (int minute = 0; minute < 3 * 1440; ++minute) {
    const auto now = at(std::fmod(minute * Minute, 24.0), minute / 1440);
    const auto next = at(std::fmod((minute + 1) * Minute, 24.0), (minute + 1) / 1440);
    double sum = 0.0;
    for (std::size_t hour = 0; hour < now.hours.size(); ++hour) {
      CHECK(now.hours[hour] >= 0.0);
      CHECK(std::abs(now.hours[hour] - next.hours[hour]) < 0.02);
      sum += now.hours[hour];
    }
    CHECK(sum == doctest::Approx(1.0));
    CHECK(glm::distance(now.tint, next.tint) < 0.01F);
    CHECK(std::abs(now.evening - next.evening) < 0.02F);
    CHECK(std::abs(now.moon - next.moon) < 0.02F);
    CHECK(std::abs(now.clouds - next.clouds) < 0.02F);
    CHECK(std::abs(now.haze - next.haze) < 0.02F);
    CHECK(std::abs(now.moonlight - next.moonlight) < 0.02F);
  }
}

TEST_CASE("the dawn begins cool and ends golden") {
  const auto first = at(5.0).tint;
  const auto last = at(6.9).tint;
  CHECK(first.b > first.r);
  CHECK(last.r > last.b);
}

TEST_CASE("the haze is thickest at dawn and thinnest at noon") {
  CHECK(at(6.0).haze > at(0.0).haze);
  CHECK(at(0.0).haze > at(12.0).haze);
  CHECK(at(18.0).haze > at(12.0).haze);
  CHECK(at(12.0).haze > 0.0F);
}

TEST_CASE("the moon lights the characters at night only") {
  CHECK(at(0.0).moonlight == 1.0F);
  CHECK(at(12.0).moonlight == 0.0F);
  CHECK(at(20.0).moonlight == doctest::Approx(0.5F));
}

TEST_CASE("the moon grows and wanes, and the darkest night can still be seen") {
  CHECK(moonOf(0) == doctest::Approx(1.0F));
  CHECK(moonOf(8) == doctest::Approx(0.0F));
  CHECK(moonOf(16) == moonOf(0));
  CHECK(at(23.0, 0).moon == doctest::Approx(1.0F));
  CHECK(at(12.0, 0).moon == 0.0F);
  CHECK(at(23.0, 8).tint.g < at(23.0, 0).tint.g);
  CHECK(at(23.0, 8).tint.g > 0.85F);
  // After midnight it is still the moon of the evening before.
  CHECK(at(1.0, 1).tint == at(23.0, 0).tint);
}

TEST_CASE("each lamp has a moment of its own, and what a wall shows goes with the nearest") {
  const Image picture = lampsAt({{20, 40}, {100, 200}, {150, 60}});
  const Image moments = lampMoments({&picture, nullptr, nullptr, nullptr});
  REQUIRE(moments.pixels.size() == std::size_t{moments.width} * moments.height * 4);
  const std::set lamps{momentAt(moments, {20, 40}), momentAt(moments, {100, 200}),
                       momentAt(moments, {150, 60})};
  CHECK(lamps.size() == 3);
  CHECK(momentAt(moments, {250, 60}) == momentAt(moments, {150, 60}));
  CHECK(lampMoments({&picture, nullptr, nullptr, nullptr}).pixels == moments.pixels);
}

TEST_CASE("a map without lamps has no moments") {
  CHECK(lampMoments({}).pixels.empty());
}
