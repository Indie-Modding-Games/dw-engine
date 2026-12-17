#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PoopAdapter.hpp>
#include <PoopPiles.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

using dwe::game::partner::EventKind;
using dwe::game::partner::PartnerEvent;
using dwe::game::partner::Tile;
using dwe::session::GameSession;
using dwe::session::PoopAdapter;
using dwe::session::SessionSystem;
using dwe::session::testing::errorOf;
using dwe::session::testing::newGameWith;
using dwe::session::testing::TestPacks;

namespace {

constexpr std::string_view PoopMap = "map/test";
constexpr Tile Standing{.x = 40, .y = 40};
// Facing the original's rotation 0 puts the pile one row up (createPoopPile).
constexpr Tile InFront{.x = 40, .y = 39};
constexpr std::int32_t PoopPileSize = 12;

std::unique_ptr<GameSession> sessionWithPoop(const TestPacks& packs, PoopAdapter*& poop) {
  auto adapter = std::make_unique<PoopAdapter>();
  poop = adapter.get();
  std::vector<std::unique_ptr<SessionSystem>> systems;
  systems.push_back(std::move(adapter));
  return newGameWith(packs, std::move(systems));
}

} // namespace

TEST_CASE("a pile the partner left waits for the field, which places it in front of the partner") {
  const TestPacks packs;
  PoopAdapter* poop = nullptr;
  auto session = sessionWithPoop(packs, poop);
  const auto& rules = poop->rules();
  CHECK((rules.has_value() && rules->look.modelSize > 0));
  CHECK_FALSE(poop->store().nextPending().has_value());

  poop->routePartnerEvent(*session,
                          PartnerEvent{.kind = EventKind::PoopedOnGround, .value = PoopPileSize});
  REQUIRE(poop->store().nextPending().has_value());
  CHECK(poop->store().nextPending().value_or(dwe::session::PendingPile{}).size == PoopPileSize);
  const auto placed = poop->store().placePending(*session, PoopMap, Standing, 0);
  REQUIRE(placed.has_value());
  CHECK(placed.value_or(Tile{}) == InFront);
  CHECK_FALSE(poop->store().nextPending().has_value());

  const auto piles = poop->store().onMap(PoopMap);
  REQUIRE(piles.size() == 1);
  CHECK(piles.front().size == PoopPileSize);
  CHECK(poop->store().onMap("map/other").empty());
  CHECK(poop->store().remove(PoopMap, InFront) == PoopPileSize);
  CHECK(poop->store().onMap(PoopMap).empty());
}

TEST_CASE("the piles go in the save and come back") {
  const TestPacks packs;
  PoopAdapter* saving = nullptr;
  auto saved = sessionWithPoop(packs, saving);
  saving->routePartnerEvent(*saved,
                            PartnerEvent{.kind = EventKind::PoopedOnGround, .value = PoopPileSize});
  REQUIRE(saving->store().placePending(*saved, PoopMap, Standing, 0).has_value());
  auto file = saved->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  REQUIRE(file->sections.contains("poop_piles"));

  PoopAdapter* loading = nullptr;
  auto loaded = sessionWithPoop(packs, loading);
  const auto read = loaded->saves().loadFile(*file);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  const auto piles = loading->store().onMap(PoopMap);
  REQUIRE(piles.size() == 1);
  CHECK(piles.front().tile == InFront);
  CHECK(piles.front().size == PoopPileSize);

  REQUIRE(loaded->startNewGame().has_value());
  CHECK(loading->store().onMap(PoopMap).empty());
}

TEST_CASE("the original's piles play their scene and are found nearer when small") {
  const TestPacks packs;
  PoopAdapter* poop = nullptr;
  auto session = sessionWithPoop(packs, poop);
  const auto& rules = poop->rules();
  REQUIRE(rules.has_value());
  CHECK((rules.has_value() && rules->wild.has_value()));
  const auto eat = rules.has_value() ? rules->eat : std::nullopt;
  REQUIRE(eat.has_value());
  const dwe::session::EatPoopRules reach = eat.value_or(dwe::session::EatPoopRules{});
  CHECK(reach.reachOf(reach.largeFrom - 1) < reach.reachOf(reach.largeFrom));
}
