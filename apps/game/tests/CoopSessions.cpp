#include "CoopSessions.hpp"

#include <CoreYaml.hpp>
#include <RmlUiBackend.hpp>
#include <SaveFile.hpp>
#include <SessionSystem.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

#include "GamePackUi.hpp"
#include "adapter_fixture.hpp"

namespace dwe::app::test {

using session::testing::errorOf;

game::coop::PlayerId SessionsGuestSide::id() const {
  REQUIRE(lobby->connection().link() != nullptr);
  return lobby->connection().link()->localPlayer();
}

std::uint64_t SessionsGuestSide::seatKey() const {
  REQUIRE(lobby->connection().link() != nullptr);
  return lobby->connection().link()->seatKey();
}

CoopSessions::CoopSessions(net::ContentPrints hostSpecies, net::ContentPrints guestSpecies) {
  auto settings = game::save::loadSaveSettings(packs_.files());
  REQUIRE_MESSAGE(settings.has_value(), errorOf(settings));
  saveSettings_ = settings.value_or(game::save::SaveSettings{});
  ui_ = createUi(&packs_.files(), nullptr);
  CoopConnectionDesc host = seats_.hostDesc();
  host.species = std::move(hostSpecies);
  host_.lobby = std::make_unique<CoopScreen>(std::move(host), *ui_, host_.events);
  host_.lobby->connection().player().setPlayerName("Mika");
  host_.game = WindowlessGame::started(packs_, nullptr, 7);
  host_.game->standOn("town");
  guest_.events.subscribe<CoopHostWorldArrived>(guest_);
  CoopConnectionDesc guest = seats_.guestDesc();
  guest.species = std::move(guestSpecies);
  guest_.lobby = std::make_unique<CoopScreen>(std::move(guest), *ui_, guest_.events);
  guest_.lobby->connection().player().setPlayerName("Ana");
  guest_.atHome = WindowlessGame::started(packs_, &guest_.home, 11);
  const auto saved = guest_.atHome->session().saves().save(GuestHomeSlot);
  REQUIRE_MESSAGE(saved.has_value(), errorOf(saved));
}

void CoopSessions::run(int ticks, net::Millis step) {
  for (int tick = 0; tick < ticks; ++tick) {
    seats_.advance(step);
    const double seconds = static_cast<double>(seats_.now.count()) / 1000.0;
    host_.lobby->tick(seconds);
    guest_.lobby->tick(seconds);
    // A guest's link the host let go of takes its bridge with it, as runGame drops its peer.
    if (host_.bridge && std::ranges::none_of(host_.lobby->connection().seating().guests(),
                                             [this](const CoopConnection::Guest& guest) {
                                               return guest.generation == host_.bridged;
                                             })) {
      host_.bridge.reset();
    }
    if (host_.bridge) {
      host_.bridge->poll(seats_.now);
      for (const auto& message : host_.bridge->drain(game::coop::MessageFeature::Species)) {
        host_.lobby->species().receive(guest_.id(), message);
      }
    }
    if (guest_.bridge) {
      guest_.bridge->poll(seats_.now);
      for (const auto& message : guest_.bridge->drain(game::coop::MessageFeature::Species)) {
        guest_.lobby->species().receive(game::coop::HostPlayerId, message);
      }
    }
  }
}

bool CoopSessions::runUntil(const std::function<bool()>& done, int limit, net::Millis step) {
  for (int tick = 0; tick < limit; ++tick) {
    if (done()) {
      return true;
    }
    run(1, step);
  }
  return done();
}

void CoopSessions::start() {
  gather();
  host_.lobby->commands().start();
  play();
}

void CoopSessions::gather() {
  host_.lobby->commands().host(false);
  REQUIRE(host_.lobby->isHost());
  run(5);
  guest_.lobby->joinCode(host_.lobby->lobby().code());
  REQUIRE(runUntil([this] { return guest_.lobby->connection().connected(); }, 200));
  guest_.route = seats_.lastJoined;
  guest_.lobby->commands().ready();
  REQUIRE(guest_.lobby->guest().selectingGuestProfile());
  const auto provided =
      guest_.lobby->guest().provideGuestSave(guest_.atHome->saveText(), GuestHomeSlot, false);
  REQUIRE_MESSAGE(provided.has_value(), errorOf(provided));
  REQUIRE(runUntil([this] { return host_.lobby->host().guestReady(); }, 200));
}

void CoopSessions::play() {
  REQUIRE(host_.lobby->host().selectingHostStart());
  const auto sent = host_.lobby->host().sendHostStart(host_.game->saveText());
  REQUIRE_MESSAGE(sent.has_value(), errorOf(sent));
  takeGuestGame();
}

void CoopSessions::takeGuestGame() {
  runUntil(
      [&] {
        guest_.events.drain();
        return guest_.hostWorld.has_value();
      },
      400);
  const std::optional<std::string> world = std::exchange(guest_.hostWorld, std::nullopt);
  if (!world) {
    FAIL("the guest got no world from the host");
    return;
  }
  guest_.game = WindowlessGame::loaded(packs_, *world);
  const auto home = guest_.lobby->guest().broughtHome();
  if (!home) {
    FAIL("the guest's lobby has no save to bring home");
    return;
  }
  const double seconds = static_cast<double>(seats_.now.count()) / 1000.0;
  REQUIRE(guest_.trip.begin(*home, guest_.lobby->connection().seating().remoteName(), seconds)
              .has_value());
  guest_.bridged = guest_.lobby->connection().handover().linkGeneration();
  guest_.bridge =
      std::make_unique<CoopGameplayBridge>(*guest_.lobby->connection().link(), guest_.hostCommands);
  guest_.lobby->connection().handover().handLinkToPlay();
  const game::coop::PlayerId id = guest_.id();
  REQUIRE(runUntil([&] { return host_.lobby->host().guestStarted(id); }, 200));
  const auto in = host_.lobby->connection().seating().guests();
  const auto guest = std::ranges::find(in, id, &CoopConnection::Guest::id);
  REQUIRE(guest != in.end());
  host_.bridged = guest->generation;
  host_.bridge = std::make_unique<CoopGameplayBridge>(*guest->link, host_.guestCommands);
  host_.lobby->connection().handover().handLinkToPlay(guest->generation);
}

std::string CoopSessions::dropGuest() {
  REQUIRE(guest_.route.has_value());
  seats_.networks.at(guest_.route.value_or(0))->cut();
  REQUIRE(runUntil([this] { return !guest_.lobby->guest().droppedFrom().empty(); }, 400,
                   net::Millis{100}));
  REQUIRE(runUntil([this] { return !host_.lobby->connection().seating().held().empty(); }, 400,
                   net::Millis{100}));
  const std::string code = guest_.lobby->guest().droppedFrom();
  host_.bridge.reset();
  guest_.bridge.reset();
  const auto played = game::save::parseSaveFile(guest_.game->saveText());
  REQUIRE_MESSAGE(played.has_value(), errorOf(played));
  if (guest_.trip.changed(*played)) {
    const double seconds = static_cast<double>(seats_.now.count()) / 1000.0;
    auto written = guest_.trip.bringHome(guest_.home, saveSettings_, *played,
                                         session::testing::SaveDate, seconds);
    REQUIRE_MESSAGE(written.has_value(), errorOf(written));
    guest_.lobby->guest().keepBrought(std::move(*written));
  }
  guest_.trip.end();
  guest_.game.reset();
  guest_.lobby->leave();
  return code;
}

void CoopSessions::rejoinGuest(std::string_view code) {
  guest_.lobby->joinCode(code);
  REQUIRE(runUntil([this] { return guest_.lobby->connection().connected(); }, 200));
  guest_.route = seats_.lastJoined;
  REQUIRE(runUntil([this] { return !host_.lobby->host().guestsWaitingForWorld().empty(); }, 400));
  for (const game::coop::PlayerId id : host_.lobby->host().guestsWaitingForWorld()) {
    const auto sent = host_.lobby->host().sendJoinInProgress(id, host_.game->saveText());
    REQUIRE_MESSAGE(sent.has_value(), errorOf(sent));
  }
  takeGuestGame();
}

} // namespace dwe::app::test
