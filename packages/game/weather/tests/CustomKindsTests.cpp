// A pack's custom weathers (apps/docs/modding/weather-kinds.md).

#include <CoreYaml.hpp>
#include <JsonSchema.hpp>
#include <WeatherKinds.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using dwe::game::weather::customLook;
using dwe::game::weather::CustomShape;
using dwe::game::weather::customWeatherId;
using dwe::game::weather::parseWeatherKinds;
using dwe::game::weather::WeatherKind;

namespace {

// The example of the modding page.
constexpr std::string_view Example = R"(
kinds:
  - id: digital_storm
    dresses: storm
    maps: [gcan*]
    look: { cloud_cover: 0.9, storm: 1, wind: 0.4 }
    veil: { colour: [0.1, 0.9, 0.5], alpha: 0.12, blend: additive }
    particles: { shape: streak, colour: [0.4, 1, 0.7], alpha: 0.8, per_screen: 60, size: 2, fall: 140, drift: 20 }
    sound: sound/weather/digital_storm
  - id: ash
    look: { cloud_cover: 0.6, fog: 0.3 }
    particles: { shape: dot, colour: [0.55, 0.55, 0.55], per_screen: 50, size: 1.5, fall: 12, drift: 6, sway: 5 }
)";

std::string readText(const std::filesystem::path& path) {
  std::ifstream file{path};
  std::stringstream text;
  text << file.rdbuf();
  return text.str();
}

} // namespace

TEST_CASE("custom weathers load: their look, veil, particles and sound, and where they dress") {
  const auto kinds = parseWeatherKinds(Example);
  REQUIRE(kinds.has_value());
  const auto* storm = kinds->named("digital_storm");
  REQUIRE(storm != nullptr);
  CHECK(storm->dresses == WeatherKind::Storm);
  CHECK(storm->look.cloudCover == doctest::Approx(0.9F));
  REQUIRE(storm->veil.has_value());
  CHECK(storm->veil->additive);
  REQUIRE(storm->particles.has_value());
  CHECK(storm->particles->shape == CustomShape::Streak);
  CHECK(storm->sound == "sound/weather/digital_storm");
  CHECK(kinds->dressing(WeatherKind::Storm, "gcan03") == storm);
  CHECK(kinds->dressing(WeatherKind::Storm, "mayo01") == nullptr);
  CHECK(kinds->dressing(WeatherKind::LightRain, "gcan03") == nullptr);
  const auto* ash = kinds->named("ash");
  REQUIRE(ash != nullptr);
  CHECK_FALSE(ash->dresses.has_value());
  CHECK(kinds->named("snow") == nullptr);
}

TEST_CASE("a custom weather's look fades with its strength and keeps the kind it dresses") {
  const auto kinds = parseWeatherKinds(Example);
  REQUIRE(kinds.has_value());
  const auto half = customLook(*kinds->named("digital_storm"), 0.5F);
  CHECK(half.cloudCover == doctest::Approx(0.45F));
  CHECK(half.storm == doctest::Approx(0.5F));
  CHECK(half.kind == WeatherKind::Storm);
  CHECK(customLook(*kinds->named("ash"), 0.0F).clear());
}

TEST_CASE("the modding page's example follows the schema") {
  auto schemaTree = dwe::core::parseYaml(
      readText(std::filesystem::path{DWE_SCHEMA_DIR} / "field_weather_kinds.schema.json"));
  REQUIRE(schemaTree.has_value());
  auto schema = dwe::core::JsonSchema::compile(*schemaTree);
  REQUIRE(schema.has_value());
  auto document = dwe::core::parseYaml(Example);
  REQUIRE(document.has_value());
  CHECK(schema->check(*document).problems.empty());
}

TEST_CASE("custom weather ids and bad custom weathers") {
  CHECK(customWeatherId("ash"));
  CHECK(customWeatherId("digital_storm2"));
  CHECK_FALSE(customWeatherId("storm"));
  CHECK_FALSE(customWeatherId("heavy-rain"));
  CHECK_FALSE(customWeatherId("Ash"));
  CHECK_FALSE(customWeatherId(""));
  CHECK_FALSE(parseWeatherKinds("kinds: [{ id: rain, look: {} }]").has_value());
  CHECK_FALSE(parseWeatherKinds("kinds: [{ id: a, look: { fog: 2 } }]").has_value());
  CHECK_FALSE(parseWeatherKinds("kinds: [{ id: a, look: {}, dresses: storm }]").has_value());
  CHECK_FALSE(parseWeatherKinds(
                  "kinds: [{ id: a, look: {}, particles: { shape: cube, colour: [1, 1, 1] } }]")
                  .has_value());
  CHECK_FALSE(parseWeatherKinds("kinds: [{ id: a, look: {} }, { id: a, look: {} }]").has_value());
}
