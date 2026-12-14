// The weather's share of the field's light (apps/docs/modules/game/weather.md, «Presentation»).

#include <WeatherLook.hpp>

#include <doctest/doctest.h>

#include "weather/WeatherLight.hpp"

using dwe::app::WeatherLight;
using dwe::app::weatherLight;
using dwe::game::weather::lookOf;
using dwe::game::weather::WeatherKind;
using dwe::game::weather::WeatherLook;

TEST_CASE("clear weather leaves the light and the sun's shadows as they are") {
  for (const WeatherKind kind : {WeatherKind::None, WeatherKind::Clear}) {
    const WeatherLight light = weatherLight(lookOf(kind));
    CHECK(light.models.r == doctest::Approx(1.0F));
    CHECK(light.models.g == doctest::Approx(1.0F));
    CHECK(light.models.b == doctest::Approx(1.0F));
    CHECK(light.sunShadow == doctest::Approx(1.0F));
  }
}

TEST_CASE("clouds lower the sun and fade its shadows, a storm darkens and cools the models") {
  const WeatherLight cloudy = weatherLight(lookOf(WeatherKind::Cloudy));
  const WeatherLight storm = weatherLight(lookOf(WeatherKind::Storm));
  CHECK(cloudy.models.g < 1.0F);
  CHECK(cloudy.models.g > 0.8F);
  CHECK(cloudy.sunShadow < 0.5F);
  CHECK(storm.models.g < cloudy.models.g);
  CHECK(storm.models.g > 0.6F);
  CHECK(storm.models.r < storm.models.b);
  CHECK(storm.sunShadow == doctest::Approx(0.15F));
  CHECK(weatherLight(lookOf(WeatherKind::HeavyRain)).sunShadow < cloudy.sunShadow);
}

TEST_CASE("the light follows a fade between weathers without jumps") {
  WeatherLook half = lookOf(WeatherKind::Storm);
  half.cloudCover *= 0.5F;
  half.rain *= 0.5F;
  half.storm *= 0.5F;
  const WeatherLight mid = weatherLight(half);
  const WeatherLight full = weatherLight(lookOf(WeatherKind::Storm));
  CHECK(mid.models.g < 1.0F);
  CHECK(mid.models.g > full.models.g);
  CHECK(mid.sunShadow > full.sunShadow);
  CHECK(weatherLight(half).near(mid));
  CHECK_FALSE(full.near(mid));
}
