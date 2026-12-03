#pragma once

#include <dwe/game/coop/protocol.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "CoopRoamGame.hpp"
#include "CoopRoamLinks.hpp"
#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/snapshot/CoopSnapshot.hpp"
#include "coop/world/CoopWorld.hpp"

namespace dwe::app::test {

// A guest's windowless game in the room: its field and its side of the shared world, fed by its
// own bridge as game.cpp does. A stalled game (a hitch, a long load) neither ticks nor reports.
class CoopRoamGuest {
public:
  CoopRoamGuest(game::coop::PlayerId id, CoopGameplayBridge& side) : world{id}, side_{&side} {}

  CoopRoamGame game;
  CoopGuestWorld world;
  bool stalled = false;

  [[nodiscard]] CoopGameplayBridge& side() { return *side_; }

  void take() {
    for (const game::coop::Message& message : side_->takeWorldMessages()) {
      world.receive(message);
    }
  }

  // FieldScene::moveCoopSelf: a place on its map or a map change to the one the host said.
  void move() {
    const auto move = world.apply(game.field, false);
    if (!move) {
      return;
    }
    if (move->map != game.field.mapId() || move->reload) {
      game.enter(move->map, move->at);
    }
    game.field.placePlayerWithPartner(move->beside ? game.field.spotBeside(move->at) : move->at);
  }

  void report(std::uint64_t tick) {
    if (auto state = world.report(game.field, false, tick)) {
      REQUIRE(side_->send(*state));
    }
    if (auto npcs = world.leadNpcs(game.field, tick)) {
      REQUIRE(side_->send(*npcs));
    }
    auto view = game.view(true);
    for (const CoopOutgoing& out : world.share(view).out) {
      REQUIRE(side_->send(out.message));
    }
  }

  // What its screen draws on its map, as game.cpp picks it: the host's snapshot there, else the
  // map players the host relays.
  [[nodiscard]] std::optional<PresentedCoopWorld> shown(net::Millis now) const {
    const std::string& here = game.field.mapId();
    auto presented = side_->presentedWorld(now);
    if (presented && presented->mapId == here) {
      return presented;
    }
    return side_->mapPlayersMap() == here ? side_->presentedMapPlayers(now) : std::nullopt;
  }

  // The other players' bodies it draws, by owner.
  [[nodiscard]] std::vector<game::coop::PlayerId> drawn(net::Millis now) const {
    std::vector<game::coop::PlayerId> owners;
    if (const auto seen = shown(now)) {
      for (const PresentedCoopEntity& entity : seen->entities) {
        if (entity.role == game::coop::EntityRole::Player && entity.owner != world.self()) {
          owners.push_back(entity.owner);
        }
      }
    }
    return owners;
  }

  // PlaySession::mirrorCoopNpcs with game.cpp's pick: the host's NPCs on its map, the lead's
  // elsewhere (none for the lead itself).
  void mirror(net::Millis now) {
    const std::string& here = game.field.mapId();
    auto presented = side_->presentedWorld(now);
    std::optional<PresentedCoopWorld> lead;
    if ((!presented || presented->mapId != here) && !world.session().leads(here)) {
      lead = side_->presentedLeadNpcs(now);
    }
    const PresentedCoopWorld* source = lead ? &*lead : presented ? &*presented : nullptr;
    const bool sameMap = source != nullptr && source->mapId == here;
    (void)game.mirror.show(
        game.field.npcs(),
        {.world = sameMap ? source : nullptr, .mapSerial = game.serial, .ready = true}, now);
  }

private:
  CoopGameplayBridge* side_;
};

// The host and its two guests in free roam, ticked frame by frame in the order of the game loop
// (apps/game/src/game.cpp): the links carry, the guests take the host's moves, every field ticks,
// each side reports and shares, and every third frame the host sends its snapshot and the map
// players.
class FreeRoamRoom {
public:
  static constexpr net::Millis Frame{16};

  CoopHostWorld host{"Host", "agumon"};
  CoopRoamGame hostGame;

  FreeRoamRoom() {
    host.setRoam(game::coop::CoopRoam::Free);
    for (std::size_t index = 0; index < CoopRoamLinks::Guests; ++index) {
      const auto id = static_cast<game::coop::PlayerId>(index + 1);
      guests_.push_back(std::make_unique<CoopRoamGuest>(id, *links_.guestSides[index]));
      REQUIRE(host.join("Guest", "gabumon", now_) == id);
      REQUIRE(hostGame.field.addPlayerNearHost(id));
    }
  }

  [[nodiscard]] CoopRoamGuest& at(game::coop::PlayerId id) { return *guests_.at(id - 1U); }
  [[nodiscard]] net::Millis now() const { return now_; }

  // The host's own map change; the scene keeps a body for every guest (PlaySession adds them).
  void hostEnter(const std::string& mapId) {
    hostGame.enter(mapId, {.position = {0.0F, 0.0F, 1500.0F}, .yaw = 0.0F});
    for (const auto& guest : guests_) {
      if (!hostGame.field.player(guest->world.self())) {
        REQUIRE(hostGame.field.addPlayerNearHost(guest->world.self()));
      }
    }
  }

  void run(int frames) {
    for (int frame = 0; frame < frames; ++frame) {
      tick();
    }
  }

private:
  void tick() {
    now_ += Frame;
    ++ticks_;
    carry();
    hostGame.field.tick(1.0F / 60.0F);
    for (const auto& guest : guests_) {
      if (!guest->stalled) {
        guest->move();
        guest->game.field.tick(1.0F / 60.0F);
      }
    }
    sendHost(host.tick(hostGame.field, hostGame.serial, std::nullopt, now_));
    for (const auto& guest : guests_) {
      if (!guest->stalled) {
        guest->report(ticks_);
      }
    }
    auto hostView = hostGame.view(false);
    sendHost(host.share(hostView).out);
    if (ticks_ % 3 == 0) {
      sendSnapshots();
    }
    for (const auto& guest : guests_) {
      guest->mirror(now_);
    }
  }

  void carry() {
    links_.room.pump(static_cast<int>(Frame.count()));
    for (std::size_t index = 0; index < CoopRoamLinks::Guests; ++index) {
      links_.hostSides[index]->poll(now_);
      links_.guestSides[index]->poll(now_);
      for (const game::coop::Message& message : links_.hostSides[index]->takeWorldMessages()) {
        host.receive(static_cast<game::coop::PlayerId>(index + 1), message, now_);
      }
      if (!guests_[index]->stalled) {
        guests_[index]->take();
      }
    }
  }

  void sendHost(const std::vector<CoopOutgoing>& out) {
    for (const CoopOutgoing& message : out) {
      REQUIRE(links_.hostSides.at(message.to - 1U)->send(message.message));
    }
  }

  void sendSnapshots() {
    const std::string& mapId = hostGame.field.mapId();
    auto snapshot = makeCoopSnapshot(hostGame.field, mapId, ++worldTick_, 0, host.away(mapId));
    REQUIRE(snapshot);
    for (const auto& side : links_.hostSides) {
      REQUIRE(side->sendHostSnapshot(*snapshot));
    }
    sendHost(host.mapPlayers(now_));
  }

  CoopRoamLinks links_;
  std::vector<std::unique_ptr<CoopRoamGuest>> guests_;
  net::Millis now_{0};
  std::uint64_t ticks_ = 0;
  std::uint32_t worldTick_ = 0;
};

} // namespace dwe::app::test
