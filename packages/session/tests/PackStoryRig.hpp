#pragma once

#include <CityAdapter.hpp>
#include <ResidentChallenges.hpp>
#include <ScriptVm.hpp>
#include <StoryAdapter.hpp>
#include <StoryFigures.hpp>
#include <StoryGameOrders.hpp>
#include <StoryPackState.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "DigimonRows.hpp"
#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

namespace dwe::session::testing {

// A rookie partner (3), two champions (5 and 11) and a rookie resident (20).
inline const std::string packStoryDigimon =
    "digimon:\n" + digimonYamlRow("rook", 20, 3, "X") + digimonYamlRow("agum", 3, 3, "X") +
    digimonYamlRow("champ", 5, 4, "X") + digimonYamlRow("nume", 11, 4, "X");

// A session with the story, the pack state, the city, the resident challenges and the story orders
// a pack story calls.
struct PackStoryRig {
  std::unique_ptr<GameSession> session;
  StoryAdapter* story = nullptr;
  StoryPackState* packState = nullptr;
  CityAdapter* city = nullptr;
  ResidentChallenges* challenges = nullptr;
  StoryFigures* figures = nullptr;
  StoryGameOrders* orders = nullptr;
};

inline PackStoryRig packStoryRig(const TestPacks& packs) {
  PackStoryRig rig;
  auto story = std::make_unique<StoryAdapter>(StoryAdapterDesc{.files = &packs.files()});
  auto packState = std::make_unique<StoryPackState>();
  auto city = std::make_unique<CityAdapter>(*story);
  city->attachPackState(packState.get());
  auto challenges = std::make_unique<ResidentChallenges>(ResidentChallengesDesc{
      .files = &packs.files(), .story = story.get(), .city = city.get(), .inventory = nullptr});
  auto figures = std::make_unique<StoryFigures>();
  auto orders = std::make_unique<StoryGameOrders>(
      StoryGameOrdersDesc{.files = &packs.files(), .story = story.get()});
  orders->attachPackState(packState.get(), city.get());
  orders->attachChallenges(challenges.get());
  rig.story = story.get();
  rig.packState = packState.get();
  rig.city = city.get();
  rig.challenges = challenges.get();
  rig.figures = figures.get();
  rig.orders = orders.get();
  std::vector<std::unique_ptr<SessionSystem>> systems;
  systems.push_back(std::move(story));
  systems.push_back(std::move(packState));
  systems.push_back(std::move(city));
  systems.push_back(std::move(challenges));
  systems.push_back(std::move(figures));
  systems.push_back(std::move(orders));
  rig.session = newGameWith(packs, std::move(systems));
  return rig;
}

// The rig's game as a save file, and a new rig that loaded one.
inline game::save::SaveFile savedFile(const PackStoryRig& rig) {
  auto file = rig.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  return *file;
}

inline PackStoryRig loadedRig(const TestPacks& packs, const game::save::SaveFile& file) {
  PackStoryRig rig = packStoryRig(packs);
  REQUIRE(rig.session->saves().loadFile(file));
  return rig;
}

// Runs Lua in the rig's story VM; it must not fail.
inline void runPackStory(const PackStoryRig& rig, std::string_view code) {
  script::ScriptVm* vm = rig.story->vm();
  REQUIRE(vm != nullptr);
  const auto ran = vm->runString(code, "pack story");
  REQUIRE_MESSAGE(ran.has_value(), errorOf(ran));
}

} // namespace dwe::session::testing
