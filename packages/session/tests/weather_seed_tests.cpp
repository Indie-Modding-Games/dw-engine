#include <GameSession.hpp>
#include <SaveFile.hpp>
#include <WeatherClimate.hpp>
#include <WeatherSeed.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <utility>
#include <vector>

#include "SessionRig.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

using dwe::session::WeatherSeed;
using dwe::session::testing::careFor;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGameWith;
using dwe::session::testing::SixtyGameHoursPerSecond;
using dwe::session::testing::TestPacks;

namespace {

constexpr double GameDaySeconds = 24.0 * 60.0 * 60.0 / SixtyGameHoursPerSecond;

struct SeedPlayed {
  std::unique_ptr<dwe::session::GameSession> session;
  WeatherSeed* weather = nullptr;
};

SeedPlayed playSeeded(const TestPacks& packs, bool withWeather, std::uint64_t seed) {
  std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
  WeatherSeed* weather = nullptr;
  if (withWeather) {
    auto made = std::make_unique<WeatherSeed>();
    weather = made.get();
    systems.push_back(std::move(made));
  }
  return {.session = newGameWith(packs, std::move(systems), nullptr, seed), .weather = weather};
}

} // namespace

TEST_CASE("the weather seed never rolls the game's random numbers") {
  const TestPacks packs;
  SeedPlayed with = playSeeded(packs, true, 11);
  SeedPlayed without = playSeeded(packs, false, 11);
  CHECK(with.weather->seed() == dwe::game::weather::weatherSeedOf(11));
  for (auto* session : {with.session.get(), without.session.get()}) {
    session->clock().setSpeed(SixtyGameHoursPerSecond);
    careFor(*session, 2 * GameDaySeconds);
  }
  // The same rolls in the same order with the weather as without it.
  CHECK(with.session->random().state() == without.session->random().state());
  CHECK(with.session->partner().random().state() == without.session->partner().random().state());
  CHECK(with.session->partner().state() == without.session->partner().state());
}

TEST_CASE("a save keeps the weather seed; a save from before the weather takes one") {
  const TestPacks packs;
  SeedPlayed saved = playSeeded(packs, true, 11);
  saved.weather->setSeed(123456789012345ULL);
  const auto file = saved.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  REQUIRE(file->sections.contains(WeatherSeed::SaveName));

  // Another seed: the loaded game's weather comes from the save.
  SeedPlayed loaded = playSeeded(packs, true, 99);
  const auto read =
      loaded.session->saves().loadFile(dwe::session::testing::session_rig::throughText(*file));
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded.weather->seed() == 123456789012345ULL);

  // A save written before the weather existed has no section: it loads and takes the session's.
  SeedPlayed old = playSeeded(packs, false, 5);
  const auto oldFile = old.session->saves().saveFile();
  REQUIRE_MESSAGE(oldFile.has_value(), errorOf(oldFile));
  CHECK_FALSE(oldFile->sections.contains(WeatherSeed::SaveName));
  SeedPlayed upgraded = playSeeded(packs, true, 99);
  upgraded.weather->setSeed(1);
  const auto readOld =
      upgraded.session->saves().loadFile(dwe::session::testing::session_rig::throughText(*oldFile));
  REQUIRE_MESSAGE(readOld.has_value(), errorOf(readOld));
  CHECK(upgraded.weather->seed() == dwe::game::weather::weatherSeedOf(99));
  // Its next save keeps that seed.
  const auto resaved = upgraded.session->saves().saveFile();
  REQUIRE_MESSAGE(resaved.has_value(), errorOf(resaved));
  SeedPlayed again = playSeeded(packs, true, 3);
  REQUIRE(again.session->saves()
              .loadFile(dwe::session::testing::session_rig::throughText(*resaved))
              .has_value());
  CHECK(again.weather->seed() == dwe::game::weather::weatherSeedOf(99));
}

TEST_CASE("a weather section that is not a seed is refused") {
  WeatherSeed weather;
  dwe::game::save::SaveSections sections;
  REQUIRE(weather.addSaveSections(sections).has_value());
  dwe::game::save::SaveFile file;
  dwe::core::YamlNode state = dwe::core::YamlNode::mapping();
  state.set("seed", dwe::core::YamlNode::scalar("cloudy"));
  file.sections.emplace(std::string{WeatherSeed::SaveName},
                        dwe::game::save::SavedSection{.version = 1, .state = state});
  CHECK_FALSE(sections.read(file).has_value());
}
