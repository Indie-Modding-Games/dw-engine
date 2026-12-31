// Two players of a co-op game with different species installed, on two windowless games.
#include <ContentPrints.hpp>
#include <CoopProtocol.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

#include "CoopSessions.hpp"
#include "coop/lobby/CoopGuestProfile.hpp"
#include "coop/lobby/CoopLobbySpecies.hpp"
#include "coop/lobby/CoopScreen.hpp"

using dwe::game::coop::HostPlayerId;
using dwe::game::coop::PlayerId;
using namespace dwe::app::test;

namespace {

constexpr std::string_view Added = "aird";
constexpr std::string_view Everybodys = "bird";

dwe::net::ContentPrints added(std::string print = "one") {
  return {{std::string{Added}, {.print = std::move(print), .name = "Added", .level = 4}}};
}

void becomes(WindowlessGame& game, std::string_view species) {
  auto partner = game.session().partner().state();
  partner.species = species;
  REQUIRE(game.session().partner().lineage().restore(partner).has_value());
}

void bring(CoopSessions& room, std::string_view species) {
  becomes(*room.guest().game, species);
  room.guest().lobby->species().bring(species);
  room.run(60);
}

bool apart(CoopSessions& room, PlayerId player) {
  const bool host = room.host().lobby->species().desk().apart(player);
  CHECK(room.guest().lobby->species().desk().apart(player) == host);
  return host;
}

bool warned(CoopSessions& room) {
  const bool host = !room.host().lobby->species().takeNotices().empty();
  return !room.guest().lobby->species().takeNotices().empty() || host;
}

} // namespace

TEST_CASE("the host is told of a species it lacks at the first start, and the second one plays") {
  CoopSessions room{{}, added()};
  becomes(*room.guest().atHome, Added);
  room.gather();
  dwe::app::CoopScreen& host = *room.host().lobby;
  CHECK(host.species().gapNames() == "Added");
  CHECK_FALSE(host.species().startsAnyway());
  host.commands().start();
  CHECK_FALSE(host.host().selectingHostStart());
  CHECK(host.species().startsAnyway());
  host.commands().start();
  room.play();
  CHECK(room.guest().game->session().partner().state().species == Added);
  CHECK(apart(room, room.guest().id()));
  CHECK_FALSE(apart(room, HostPlayerId));
}

TEST_CASE("species that nobody brings do not stop the start") {
  CoopSessions room{added("one"), added("other")};
  room.gather();
  room.host().lobby->commands().start();
  CHECK(room.host().lobby->species().gapNames().empty());
  room.play();
  CHECK_FALSE(apart(room, room.guest().id()));
}

TEST_CASE("a partner whose species is another version in the host's game stays with the others") {
  CoopSessions room{added("one"), added("other")};
  room.start();
  bring(room, Added);
  CHECK(room.guest().game->session().partner().state().species == Added);
  CHECK_FALSE(apart(room, room.guest().id()));
  CHECK_FALSE(warned(room));
}

TEST_CASE("a partner that evolves in the game sets itself apart, and joins the others again when "
          "everybody has its species") {
  CoopSessions room{{}, added()};
  room.start();
  const PlayerId guest = room.guest().id();
  CHECK_FALSE(apart(room, guest));
  bring(room, Added);
  CHECK(apart(room, guest));
  CHECK(room.host().lobby->species().takeNotices().size() == 1);
  CHECK(room.guest().lobby->species().takeNotices().size() == 1);
  bring(room, Everybodys);
  CHECK_FALSE(apart(room, guest));
  bring(room, Added);
  CHECK(apart(room, guest));
  CHECK_FALSE(warned(room));
}

TEST_CASE("a guest that drops and comes back with a species the host lacks is still apart") {
  CoopSessions room{{}, added()};
  room.start();
  const PlayerId guest = room.guest().id();
  bring(room, Added);
  const std::string code = room.dropGuest();
  room.run(5);
  CHECK_FALSE(room.host().lobby->species().desk().apart(guest));
  room.rejoinGuest(code);
  room.run(60);
  REQUIRE(room.guest().id() == guest);
  CHECK(room.guest().game->session().partner().state().species == Added);
  CHECK(apart(room, guest));
  bring(room, Everybodys);
  CHECK_FALSE(apart(room, guest));
}

TEST_CASE("a co-op game saved with such a partner loads in a new room, and warns again") {
  // One room at a time: the user interface is one for the process.
  const std::string saved = [] {
    CoopSessions first{{}, added()};
    first.start();
    bring(first, Added);
    return first.guest().game->saveText();
  }();
  CoopSessions second{{}, added()};
  auto home = dwe::app::extractCoopGuestPartnerProfile(saved);
  REQUIRE(home.has_value());
  CHECK(home->species == Added);
  becomes(*second.guest().atHome, home->species);
  second.gather();
  second.host().lobby->commands().start();
  CHECK_FALSE(second.host().lobby->host().selectingHostStart());
  second.host().lobby->commands().start();
  second.play();
  CHECK(second.guest().game->session().partner().state().species == Added);
  CHECK(apart(second, second.guest().id()));
}
