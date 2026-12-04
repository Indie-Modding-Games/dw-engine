// A guest that drops out of a co-op game and comes back (#356), end to end on two windowless games:
// the game's own lobby, gameplay bridges, guest return and battle referee over loopback links.
#include <dwe/core/yaml.hpp>
#include <dwe/game/save/save_file.hpp>
#include <dwe/session/session_rules.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include "CoopSessions.hpp"
#include "CoopSharedBattle.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/lobby/CoopGuestProfile.hpp"
#include "coop/lobby/CoopGuestReturn.hpp"
#include "packages/game/inventory/tests/fixture.hpp"

using namespace dwe::app::test;
namespace items = dwe::game::inventory::testing;
namespace save = dwe::game::save;

namespace {

// What the guest takes home and brings back: its partner and its bag.
struct GuestOwn {
  dwe::game::partner::PartnerState partner;
  std::int32_t buns = 0;
  std::int32_t steaks = 0;
};

GuestOwn ownOf(WindowlessGame& game) {
  return {.partner = game.session().partner().state(),
          .buns = game.bag().totalOf(items::handleOf(items::Bun)),
          .steaks = game.bag().totalOf(items::handleOf(items::Steak))};
}

// The guest grows its partner and fills its bag while it plays in the host's world.
GuestOwn playAsGuest(WindowlessGame& game, std::int32_t round) {
  auto partner = game.session().partner().state();
  partner.stats.base[dwe::game::partner::Stat::Offense] += 10 * round;
  partner.stats.base[dwe::game::partner::Stat::Brain] += 5 * round;
  REQUIRE(game.session().partner().restore(partner).has_value());
  REQUIRE(game.bag().add(items::handleOf(items::Bun), round).added == round);
  REQUIRE(game.bag().add(items::handleOf(items::Steak), 1).added == 1);
  return ownOf(game);
}

// The host's world as a save holds it: everything but what each player keeps of its own.
std::map<std::string, dwe::core::YamlNode, std::less<>> worldOf(std::string_view saveText) {
  const auto file = save::parseSaveFile(saveText);
  REQUIRE(file.has_value());
  std::map<std::string, dwe::core::YamlNode, std::less<>> world{
      {"map", dwe::core::YamlNode::scalar(file->header.summary.map)}};
  for (const auto& [name, section] : file->sections) {
    const bool own = std::ranges::contains(dwe::app::CoopGuestOwnSections, name) ||
                     name == dwe::app::CoopReturnSection || name == dwe::session::TamerSection;
    if (!own) {
      world.emplace(name, section.state);
    }
  }
  return world;
}

void checkBack(CoopSessions& room, dwe::game::coop::PlayerId id, std::uint64_t key,
               const GuestOwn& own) {
  CoopGuestSide& guest = room.guest();
  REQUIRE(guest.game != nullptr);
  CHECK(guest.lobby->connection().seating().returning());
  CHECK(guest.id() == id);
  CHECK(guest.seatKey() == key);
  CHECK(room.host().lobby->connection().seating().held().empty());
  const GuestOwn back = ownOf(*guest.game);
  CHECK(back.partner.species == own.partner.species);
  CHECK(back.partner.stats == own.partner.stats);
  CHECK(back.buns == own.buns);
  CHECK(back.steaks == own.steaks);
  CHECK(worldOf(guest.game->saveText()) == worldOf(room.host().game->saveText()));
  CHECK(guest.game->session().clock().elapsedFrames() ==
        room.host().game->session().clock().elapsedFrames());
}

} // namespace

TEST_CASE("a co-op guest that drops on the field map comes back to its seat, partner, bag and "
          "the host's world") {
  CoopSessions room;
  room.start();
  const auto id = room.guest().id();
  const auto key = room.guest().seatKey();
  CHECK(id != dwe::game::coop::HostPlayerId);
  CHECK(key != 0);
  CHECK(worldOf(room.guest().game->saveText()) == worldOf(room.host().game->saveText()));

  const GuestOwn own = playAsGuest(*room.guest().game, 2);
  const std::string code = room.dropGuest();
  CHECK(room.host().lobby->connection().seating().held() ==
        std::vector<dwe::game::coop::PlayerId>{id});
  // The host's world goes on without it.
  room.host().game->session().clock().advanceFrames(3600);
  room.rejoinGuest(code);
  checkBack(room, id, key, own);
}

TEST_CASE("a co-op guest that drops mid-battle comes back to its seat, partner, bag and the host's "
          "world, its partner gone from the battle") {
  CoopSessions room;
  room.start();
  const auto id = room.guest().id();
  const auto key = room.guest().seatKey();
  const GuestOwn own = playAsGuest(*room.guest().game, 3);
  const auto fighter = offeredPartnerOf(*room.guest().game);
  CoopSharedBattle shared{room, allyBattleOf(fighter, id)};
  shared.offer(fighter);
  shared.begin("town");
  shared.play(60);
  REQUIRE_FALSE(shared.battle.finished());

  const std::string code = room.dropGuest();
  shared.guestDropped();
  CHECK_FALSE(shared.referee.present(id));
  shared.finish();
  // Its partner ran off the host's battle, which went on without it to its end.
  const auto last = dwe::app::coopBattleFrameOf(shared.battle, shared.ally);
  CHECK(last.fighters.at(shared.ally).ranOff);
  CHECK(shared.host.outcome.has_value());
  CHECK_FALSE(shared.guest.outcome.has_value());
  CHECK_FALSE(shared.mirror.running().has_value());

  room.host().game->session().clock().advanceFrames(1800);
  room.rejoinGuest(code);
  checkBack(room, id, key, own);
}
