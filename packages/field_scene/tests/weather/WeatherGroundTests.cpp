// Wet ground and snow cover (apps/docs/modules/game/weather.md, «Presentation»).

#include <MapColors.hpp>
#include <WeatherLook.hpp>
#include <WeatherParticles.hpp>

#include <doctest/doctest.h>

#include "weather/WeatherGround.hpp"

using dwe::app::advanceGround;
using dwe::app::DryingSeconds;
using dwe::app::GroundCover;
using dwe::app::groundGrade;
using dwe::app::groundQuads;
using dwe::app::settledGround;
using dwe::app::WeatherFrame;
using dwe::app::WettingSeconds;
using dwe::game::weather::lookOf;
using dwe::game::weather::WeatherKind;
using dwe::render::MapGrade;

namespace {

GroundCover after(GroundCover cover, WeatherKind kind, double seconds) {
  for (double t = 0.0; t < seconds; t += 0.5) {
    cover = advanceGround(cover, lookOf(kind), 0.5);
  }
  return cover;
}

} // namespace

TEST_CASE("the ground gets wet in the rain and dries after it") {
  const GroundCover wet = after({}, WeatherKind::HeavyRain, WettingSeconds);
  CHECK(wet.wet == doctest::Approx(1.0F));
  const GroundCover half = after(wet, WeatherKind::Clear, DryingSeconds / 2.0);
  CHECK(half.wet == doctest::Approx(0.5F).epsilon(0.02));
  CHECK(after(wet, WeatherKind::Clear, DryingSeconds + 1.0).bare());
  CHECK(advanceGround(wet, lookOf(WeatherKind::Clear), 0.0).wet == doctest::Approx(1.0F));
}

TEST_CASE("snow piles up while it snows and melts after, faster in the rain") {
  const GroundCover snowed = after({}, WeatherKind::HeavySnow, 60.0);
  CHECK(snowed.snow == doctest::Approx(1.0F));
  CHECK(snowed.wet == doctest::Approx(0.0F));
  const GroundCover clear = after(snowed, WeatherKind::Clear, 30.0);
  const GroundCover rain = after(snowed, WeatherKind::LightRain, 30.0);
  CHECK(clear.snow < snowed.snow);
  CHECK(rain.snow < clear.snow);
}

TEST_CASE("a weather shown at once shows its ground at once") {
  CHECK(settledGround(lookOf(WeatherKind::Storm)).wet == doctest::Approx(1.0F));
  CHECK(settledGround(lookOf(WeatherKind::HeavySnow)).snow == doctest::Approx(1.0F));
  CHECK(settledGround(lookOf(WeatherKind::Clear)).bare());
}

TEST_CASE("wet ground is darker and richer, snow paler and greyer, bare ground as it was") {
  const MapGrade season{.saturation = 0.9F, .lift = 0.02F};
  const MapGrade bare = groundGrade(season, {}, 1.0F);
  CHECK(bare.saturation == doctest::Approx(0.9F));
  CHECK(bare.gain.g == doctest::Approx(1.0F));
  CHECK(bare.lift == doctest::Approx(0.02F));
  const MapGrade wet = groundGrade(season, {.wet = 1.0F}, 1.0F);
  CHECK(wet.gain.g < 0.9F);
  CHECK(wet.saturation > season.saturation);
  const MapGrade snow = groundGrade(season, {.snow = 1.0F}, 1.0F);
  CHECK(snow.lift > season.lift);
  CHECK(snow.saturation < season.saturation);
  CHECK(snow.gain.b > snow.gain.r);
  CHECK(groundGrade(season, {.snow = 1.0F}, 0.0F).lift < snow.lift);
}

TEST_CASE("the cover draws a sheen and a blanket on the lower part of the area") {
  const WeatherFrame frame{
      .areaOrigin = {160.0F, 0.0F}, .areaSize = {960.0F, 720.0F}, .scale = 3.0F};
  CHECK(groundQuads({}, frame).empty());
  const auto quads = groundQuads({.wet = 1.0F, .snow = 0.5F}, frame);
  REQUIRE(quads.size() == 2);
  for (const auto& quad : quads) {
    CHECK(quad.corners[0].y > 0.0F);
    CHECK(quad.corners[3].y == doctest::Approx(720.0F));
    CHECK(quad.cornerAlpha[0] == doctest::Approx(0.0F));
    CHECK(quad.cornerAlpha[3] > 0.0F);
  }
}
