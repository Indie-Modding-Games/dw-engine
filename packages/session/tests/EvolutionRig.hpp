#pragma once

#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <PartnerState.hpp>
#include <SaveAutosave.hpp>
#include <StoryAdapter.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "AdapterRig.hpp"
#include "adapter_fixture.hpp"

// Sessions with the evolution adapter on the fixture's tables (packages/game/evolution/tests), for
// the evolution adapter's tests.
namespace evolution_rig {

using dwe::game::evolution::testing::TableFixture;
using dwe::game::partner::PartnerState;
using dwe::game::save::AutosaveReason;
using dwe::game::save::MemorySaveStorage;
using dwe::session::EvolutionAdapter;
using dwe::session::EvolutionAdapterDesc;
using dwe::session::GameSession;
using dwe::session::SessionSystem;
using dwe::session::StoryAdapter;
using dwe::session::StoryAdapterDesc;
using dwe::session::testing::TestPacks;

// The baby's check hour (rules/original/evolution.yaml: check_hours.baby).
inline constexpr std::int32_t BabyHours = 6;
inline constexpr std::int32_t HighStat = 990;
inline constexpr std::int32_t HighHpMp = 9000;

// A session with the evolution adapter on the fixture's tables; `adapter` points to it.
inline std::unique_ptr<GameSession> sessionWithEvolution(const TestPacks& packs,
                                                         const TableFixture& fixture,
                                                         EvolutionAdapter*& adapter,
                                                         MemorySaveStorage* storage = nullptr) {
  auto made = dwe::session::testing::evolutionAdapter(packs, fixture);
  adapter = made.get();
  std::vector<std::unique_ptr<SessionSystem>> systems;
  systems.push_back(std::move(made));
  return dwe::session::testing::newGameWith(packs, std::move(systems), storage);
}

// A session with the evolution adapter on the fixture's tables, on the test packs.
struct EvolutionGame {
  TestPacks packs;
  TableFixture fixture;
  EvolutionAdapter* adapter = nullptr;
  std::unique_ptr<GameSession> session = sessionWithEvolution(packs, fixture, adapter);
};

// A session with the story and the evolution adapter on it, as the game builds them: the story owns
// the raised forms and a save without the story section takes them from the evolution section.
struct StoryEvolution {
  std::unique_ptr<GameSession> session;
  EvolutionAdapter* evolution = nullptr;
  StoryAdapter* story = nullptr;
};

inline StoryEvolution sessionWithStory(const TestPacks& packs, const TableFixture& fixture) {
  auto story = std::make_unique<StoryAdapter>(StoryAdapterDesc{.files = &packs.files()});
  auto evolution = std::make_unique<EvolutionAdapter>(EvolutionAdapterDesc{
      .files = &packs.files(), .tables = fixture.build(), .story = story.get()});
  story->record().setSavedRaised(
      [adapter = evolution.get()] { return adapter->parts().record.state().raised; });
  StoryEvolution made{.session = nullptr, .evolution = evolution.get(), .story = story.get()};
  std::vector<std::unique_ptr<SessionSystem>> systems;
  systems.push_back(std::move(evolution));
  systems.push_back(std::move(story));
  made.session = dwe::session::testing::newGameWith(packs, std::move(systems));
  return made;
}

// The partner's state changed by `change`, restored into it.
template <typename Change>
void changePartner(GameSession& session, Change change) {
  PartnerState state = session.partner().state();
  change(state);
  REQUIRE(session.partner().lineage().restore(state).has_value());
}

using dwe::session::testing::autosavedFor;

// The partner turned into the baby at its check hour.
inline void dueBaby(GameSession& session) {
  changePartner(session, [](PartnerState& state) {
    state.species = "bota";
    state.evolution.hours = BabyHours;
  });
}

// A tenth of a second of play at a game minute per real second.
inline void playTenth(GameSession& session) {
  session.clock().setSpeed(1.0);
  session.tick(0.1);
}

} // namespace evolution_rig
