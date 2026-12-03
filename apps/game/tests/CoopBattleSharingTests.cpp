// One co-op battle on two windowless games (coop-combat.md): the host runs it with the guest's
// partner beside its own, the guest follows it over the gameplay bridge and commands its partner.
#include <dwe/game/battle/state.hpp>
#include <dwe/game/coop/protocol.hpp>

#include <doctest/doctest.h>

#include "CoopSessions.hpp"
#include "CoopSharedBattle.hpp"

using namespace dwe::app::test;
using dwe::game::battle::Command;

TEST_CASE("a co-op battle shows the guest the host's attacks, every fighter's HP, its result and "
          "its checksum") {
  CoopSessions room;
  room.start();
  const auto fighter = offeredPartnerOf(*room.guest().game);
  CoopSharedBattle shared{room, allyBattleOf(fighter, room.guest().id())};
  shared.offer(fighter);
  shared.begin("town");
  shared.play(40);
  shared.guestCommands(Command::Attack);
  shared.play(120);
  shared.guestCommands(Command::YourCall);
  shared.finish();

  CHECK(shared.commands == 2);
  REQUIRE_FALSE(shared.host.attacks.empty());
  CHECK(shared.guest.attacks == shared.host.attacks);
  REQUIRE(shared.host.hp.size() == shared.frames);
  CHECK(shared.guest.hp == shared.host.hp);
  REQUIRE(shared.host.outcome.has_value());
  CHECK(shared.guest.outcome == shared.host.outcome);
  CHECK(shared.guest.digest == shared.host.digest);
}
