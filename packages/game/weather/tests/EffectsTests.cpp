#include <CoreYaml.hpp>
#include <WeatherEffects.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include "SchemaCheck.hpp"

namespace {

using dwe::game::weather::WeatherEffectRules;
using dwe::game::weather::WeatherKind;

dwe::ruleset::Section sectionOf(std::string_view text) {
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node.has_value());
  return {.name = std::string{dwe::game::weather::WeatherEffectsSection},
          .owner = "test",
          .file = "rules/test/weather_effects.yaml",
          .node = std::move(*node)};
}

std::string errorOf(std::string_view text) {
  const auto rules = dwe::game::weather::readWeatherEffectRules(sectionOf(text));
  return rules ? std::string{} : rules.error().message;
}

WeatherEffectRules rulesOf(std::string_view text) {
  auto rules = dwe::game::weather::readWeatherEffectRules(sectionOf(text));
  REQUIRE_MESSAGE(rules.has_value(), rules.error().message);
  return std::move(*rules);
}

const std::array<std::string, 8> Specialties{"fire", "battle", "air",   "earth",
                                             "ice",  "mech",   "filth", "light"};

} // namespace

TEST_CASE("weather effects: the base pack's section follows its schema and reads") {
  const std::string text = weather_test::readText(std::filesystem::path{DWE_GAME_PACK} / "rules" /
                                                  "original" / "weather_effects.yaml");
  const auto schema = weather_test::schemaNamed("ruleset_weather_effects.schema.json");
  CHECK(weather_test::problemsOf(schema, text).empty());
  const WeatherEffectRules rules = rulesOf(text);
  REQUIRE(rules.battleRow(WeatherKind::Storm) != nullptr);
  CHECK(rules.battleRow(WeatherKind::Cloudy) == nullptr);
  REQUIRE(rules.spawnRow(WeatherKind::HeavySnow) != nullptr);
  CHECK(rules.spawnRow(WeatherKind::Cloudy) == nullptr);
}

TEST_CASE("weather effects: a weather's battle changes land on their specialties' numbers") {
  const WeatherEffectRules rules =
      rulesOf("battle:\n  storm: {air: 20, mech: -10}\n  fog: {light: -15}\n");
  const auto storm = dwe::game::weather::specialtyPercents(rules, WeatherKind::Storm, Specialties);
  REQUIRE(storm.size() == Specialties.size());
  CHECK(storm[2] == 20);
  CHECK(storm[5] == -10);
  CHECK(storm[0] == 0);
  CHECK(dwe::game::weather::specialtyPercents(rules, WeatherKind::Fog, Specialties)[7] == -15);
  CHECK(dwe::game::weather::specialtyPercents(rules, WeatherKind::Clear, Specialties).empty());
  CHECK(dwe::game::weather::specialtyPercents(rules, WeatherKind::None, Specialties).empty());
}

TEST_CASE("weather effects: no section, or an empty one, changes nothing") {
  CHECK(rulesOf("{}").battle.empty());
  CHECK(errorOf("battle: {}").empty());
}

TEST_CASE("weather effects: unknown weathers and keys are errors") {
  CHECK(errorOf("battle:\n  drizzle: {fire: 5}\n").contains("unknown weather 'drizzle'"));
  CHECK(errorOf("battle:\n  none: {fire: 5}\n").contains("unknown weather 'none'"));
  CHECK(errorOf("battle:\n  rain: {fire: 5}\n").contains("unknown weather 'rain'"));
  CHECK_FALSE(errorOf("rain_bonus: 3\n").empty());
  CHECK_FALSE(errorOf("battle:\n  storm: 20\n").empty());
}

TEST_CASE("weather effects: a weather's spawns read and pick by chance, weight and stage") {
  const WeatherEffectRules rules =
      rulesOf("spawns:\n  fog:\n    chance: 30\n    species: {ghost: 3, shade: 1, giant: 5}\n");
  const auto* fog = rules.spawnRow(WeatherKind::Fog);
  REQUIRE(fog != nullptr);
  CHECK(fog->chance == 30);
  REQUIRE(fog->species.size() == 3);
  CHECK(rules.spawnRow(WeatherKind::Storm) == nullptr);
  const auto small = [](std::string_view id) { return id != "giant"; };
  CHECK_FALSE(dwe::game::weather::weatherSpawn(*fog, 30, small).has_value());
  CHECK_FALSE(dwe::game::weather::weatherSpawn(*fog, 99, small).has_value());
  int ghosts = 0;
  for (std::uint64_t roll = 0; roll < 3000; roll += 100) {
    const auto picked = dwe::game::weather::weatherSpawn(*fog, roll + 7, small);
    REQUIRE(picked.has_value());
    CHECK(*picked != "giant");
    ghosts += *picked == "ghost" ? 1 : 0;
  }
  CHECK(ghosts > 10);
  CHECK_FALSE(dwe::game::weather::weatherSpawn(*fog, 7, [](std::string_view) { return false; }));
}

TEST_CASE("weather effects: a bad spawns block fails with its reason") {
  CHECK(errorOf("spawns:\n  fog: {chance: 10}\n").find("species") != std::string::npos);
  CHECK(errorOf("spawns:\n  fog: {chance: 10, species: [a]}\n").find("mapping") !=
        std::string::npos);
  CHECK(errorOf("spawns:\n  drizzle: {chance: 10, species: {a: 1}}\n").find("drizzle") !=
        std::string::npos);
}

TEST_CASE("weather effects: a species' liked weather comes from its row, else its specialty") {
  const WeatherEffectRules rules =
      rulesOf("mood:\n  every_minutes: 60\n  liked: 2\n  disliked: -1\n"
              "  specialties:\n    fire: {likes: clear, dislikes: heavy_rain}\n"
              "  species:\n    frog: {likes: heavy_rain, dislikes: clear}\n");
  const dwe::game::weather::WeatherMoodRules& mood = rules.mood;
  CHECK(mood.everyMinutes == 60);
  const auto fire = mood.likesOf("lizard", "fire");
  REQUIRE(fire.has_value());
  CHECK(fire->likes == WeatherKind::Clear);
  const auto frog = mood.likesOf("frog", "fire");
  REQUIRE(frog.has_value());
  CHECK(frog->likes == WeatherKind::HeavyRain);
  CHECK_FALSE(mood.likesOf("rock", "earth").has_value());
  CHECK(mood.changeUnder(*fire, WeatherKind::Clear) == 2);
  CHECK(mood.changeUnder(*fire, WeatherKind::HeavyRain) == -1);
  CHECK(mood.changeUnder(*fire, WeatherKind::Fog) == 0);
  CHECK(mood.changeUnder(*fire, WeatherKind::None) == 0);
}

TEST_CASE("weather effects: the base pack names a liked weather for every base specialty") {
  const std::string text = weather_test::readText(std::filesystem::path{DWE_GAME_PACK} / "rules" /
                                                  "original" / "weather_effects.yaml");
  const WeatherEffectRules rules = rulesOf(text);
  CHECK(rules.mood.everyMinutes > 0);
  for (const std::string_view name : dwe::game::weather::BaseSpecialtyNames) {
    CHECK_MESSAGE(rules.mood.likesOf("", name).has_value(), name);
  }
}

TEST_CASE("weather effects: a bad mood block fails with its reason") {
  CHECK(errorOf("mood:\n  every_minutes: 60\n  liked: 1\n  disliked: -1\n"
                "  specialties:\n    fire: {likes: sunny, dislikes: fog}\n")
            .contains("sunny"));
  CHECK_FALSE(errorOf("mood:\n  every_minutes: 60\n  bogus: 1\n").empty());
}

TEST_CASE(
    "weather effects: the exposure block reads its rows; the base pack has rain, snow and storm") {
  const WeatherEffectRules rules = rulesOf("exposure:\n  after_minutes: 60\n  every_minutes: 30\n"
                                           "  weathers:\n    storm: {tiredness: 3, sickness: 5}\n");
  CHECK(rules.exposure.afterMinutes == 60);
  REQUIRE(rules.exposure.row(WeatherKind::Storm) != nullptr);
  CHECK(rules.exposure.row(WeatherKind::Storm)->sickness == 5);
  CHECK(rules.exposure.row(WeatherKind::Clear) == nullptr);
  CHECK(errorOf("exposure:\n  after_minutes: 60\n  every_minutes: 30\n"
                "  weathers:\n    hail: {tiredness: 3, sickness: 5}\n")
            .contains("hail"));
  const WeatherEffectRules base = rulesOf(weather_test::readText(
      std::filesystem::path{DWE_GAME_PACK} / "rules" / "original" / "weather_effects.yaml"));
  for (const WeatherKind kind :
       {WeatherKind::HeavyRain, WeatherKind::HeavySnow, WeatherKind::Storm}) {
    CHECK(base.exposure.row(kind) != nullptr);
  }
  CHECK(base.exposure.row(WeatherKind::Clear) == nullptr);
}

TEST_CASE("weather effects: the fishing block gives a percent per weather, 0 for the others") {
  const WeatherEffectRules rules = rulesOf("fishing:\n  heavy_rain: 30\n  storm: -40\n");
  CHECK(rules.fishing.percentUnder(WeatherKind::HeavyRain) == 30);
  CHECK(rules.fishing.percentUnder(WeatherKind::Storm) == -40);
  CHECK(rules.fishing.percentUnder(WeatherKind::Clear) == 0);
  CHECK(rules.fishing.percentUnder(WeatherKind::None) == 0);
  CHECK(errorOf("fishing:\n  storm: -400\n").contains("-100"));
  CHECK(errorOf("fishing:\n  drizzle: 5\n").contains("drizzle"));
}

TEST_CASE("weather effects: the harvest block reads its spells and changes covered amounts") {
  const WeatherEffectRules rules =
      rulesOf("harvest:\n  scripts: [164]\n  items: [meat]\n  look_back_hours: 24\n"
              "  rain: [heavy_rain]\n  wet: {rainy_hours: 6, percent: 50}\n"
              "  dry: {rainy_hours: 1, percent: -50}\n");
  CHECK(rules.harvest.covers(164, "meat"));
  CHECK_FALSE(rules.harvest.covers(165, "meat"));
  CHECK_FALSE(rules.harvest.covers(164, "sirloin"));
  CHECK(rules.harvest.rainy(WeatherKind::HeavyRain));
  CHECK_FALSE(rules.harvest.rainy(WeatherKind::Cloudy));
  CHECK(rules.harvest.percentAfter(6) == 50);
  CHECK(rules.harvest.percentAfter(3) == 0);
  CHECK(rules.harvest.percentAfter(1) == -50);
  CHECK(dwe::game::weather::harvestAmount(5, 50) == 8);
  CHECK(dwe::game::weather::harvestAmount(1, -50) == 1);
  CHECK(dwe::game::weather::harvestAmount(3, 0) == 3);
  CHECK(WeatherEffectRules{}.harvest.percentAfter(0) == 0);
  CHECK(errorOf("harvest:\n  scripts: [1]\n  items: [meat]\n  look_back_hours: 24\n  rain: []\n"
                "  wet: {rainy_hours: 2, percent: 10}\n  dry: {rainy_hours: 2, percent: -10}\n")
            .contains("under wet"));
  CHECK(errorOf("harvest:\n  scripts: [1]\n  items: [meat]\n  look_back_hours: 0\n  rain: []\n"
                "  wet: {rainy_hours: 2, percent: 10}\n  dry: {rainy_hours: 0, percent: -10}\n")
            .contains("look_back_hours"));
}
