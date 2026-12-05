#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>
#include <SaveStorage.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string_view>
#include <vector>

#include "SessionRig.hpp"
#include "session_fixture.hpp"

using dwe::game::partner::EventKind;
using dwe::game::partner::PartnerEvent;
using dwe::game::partner::PartnerState;
using dwe::game::save::AutosaveReason;
using dwe::game::save::MemorySaveStorage;
using dwe::session::GameSession;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGame;
using dwe::session::testing::SixtyGameHoursPerSecond;
using dwe::session::testing::TestPacks;
using dwe::session::testing::Tick;
using dwe::session::testing::session_rig::has;
using dwe::session::testing::session_rig::play;
using dwe::session::testing::session_rig::savedFor;
using dwe::session::testing::session_rig::throughText;

namespace {

// Leaves the partner almost no life left, starving and unrelieved, so that it dies soon.
void makePartnerDie(GameSession& session) {
  PartnerState dying = session.partner().state();
  dying.life.remainingLifetime = 1;
  dying.hunger.foodLevel = 1'000'000;
  dying.toilet.poopLevel = 1'000'000;
  REQUIRE(session.partner().restore(dying).has_value());
}

} // namespace

TEST_CASE("a partner that dies is reborn as a baby") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  std::vector<PartnerEvent> events;
  for (std::int32_t step = 0; step < 120 && !has(events, EventKind::Reborn); ++step) {
    session->tick(Tick);
    const std::vector<PartnerEvent> tickEvents = session->care().takePartnerEvents();
    events.insert(events.end(), tickEvents.begin(), tickEvents.end());
  }
  CHECK(has(events, EventKind::Died));
  CHECK(has(events, EventKind::Reborn));
  CHECK(session->partner().alive());
  constexpr std::array<std::string_view, 4> Babies{"bota", "puni", "poyo", "yura"};
  CHECK(std::ranges::find(Babies, session->partner().state().species) != Babies.end());
}

TEST_CASE("the partner's events wait for the game to take them, whatever the ticks between") {
  // The game takes them once a frame and runs as many ticks as the frame's time needs: an event of
  // any of them (a sickness, a death) reaches its notice or its scene.
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  session->care().setRebirthByStory(true);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  for (std::int32_t step = 0; step < 120 && session->partner().alive(); ++step) {
    session->tick(Tick);
  }
  REQUIRE_FALSE(session->partner().alive());
  session->tick(Tick);
  session->tick(Tick);
  const std::vector<PartnerEvent> events = session->care().takePartnerEvents();
  CHECK(has(events, EventKind::Died));
  CHECK(session->care().takePartnerEvents().empty());
}

TEST_CASE("a partner whose death the story plays waits for the story's rebirth and its egg") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  session->care().setRebirthByStory(true);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  std::vector<PartnerEvent> events;
  for (std::int32_t step = 0; step < 120 && !has(events, EventKind::Died); ++step) {
    session->tick(Tick);
    const std::vector<PartnerEvent> tickEvents = session->care().takePartnerEvents();
    events.insert(events.end(), tickEvents.begin(), tickEvents.end());
  }
  REQUIRE(has(events, EventKind::Died));
  session->tick(Tick);
  CHECK_FALSE(session->partner().alive());
  constexpr std::size_t LastEgg = 3;
  session->care().rebirthPartner(LastEgg);
  CHECK(session->partner().alive());
  CHECK(session->partner().state().species == "yura");
}

TEST_CASE("the player counts the first partner raised and one more for each partner reborn") {
  const TestPacks packs;
  const auto session = newGame(packs, nullptr);
  // main_menu.c: initializeDefaultSavegame sets raisedCount to 1.
  CHECK(session->progress().tamer().raised == 1);
  session->care().setRebirthByStory(true);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  for (std::int32_t step = 0; step < 120 && session->partner().alive(); ++step) {
    session->tick(Tick);
    (void)session->care().takePartnerEvents();
  }
  REQUIRE_FALSE(session->partner().alive());
  session->care().rebirthPartner(0);
  REQUIRE(session->partner().alive());
  // partner_impl.c: initializeReincarnatedPartner adds one.
  CHECK(session->progress().tamer().raised == 2);

  const auto saved = session->saves().saveFile();
  REQUIRE_MESSAGE(saved.has_value(), errorOf(saved));
  const auto loaded = newGame(packs, nullptr, 99);
  const auto read = loaded->saves().loadFile(throughText(*saved));
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loaded->progress().tamer().raised == 2);
}

TEST_CASE("a partner reborn after dying autosaves") {
  const TestPacks packs;
  MemorySaveStorage storage;
  const auto session = newGame(packs, &storage);
  makePartnerDie(*session);
  session->clock().setSpeed(SixtyGameHoursPerSecond);
  constexpr double DeathAndCoalesceSeconds = 30.0;
  CHECK(savedFor(play(*session, DeathAndCoalesceSeconds), AutosaveReason::PartnerReborn));
}
