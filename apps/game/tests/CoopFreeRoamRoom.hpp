#pragma once

#include <CoopProtocol.hpp>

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
  CoopRoamGuest(game::coop::PlayerId id, CoopGameplayBridge& side) : world_{id}, side_{&side} {}

  [[nodiscard]] CoopRoamGame& game() { return game_; }
  [[nodiscard]] CoopGuestWorld& world() { return world_; }
  [[nodiscard]] CoopGameplayBridge& side() { return *side_; }
  [[nodiscard]] bool stalled() const { return stalled_; }
  void stall(bool stalled) { stalled_ = stalled; }

  void take() {
    for (const game::coop::Message& message : side_->drain(game::coop::MessageFeature::World)) {
      world_.receive(message);
    }
  }

  // CoopViews::moveCoopSelf: a place on its map or a map change to the one the host said.
  void move() {
    const auto move = world_.apply(game_.field, false);
    if (!move) {
      return;
    }
    if (move->map != game_.field.terrain().mapId() || move->reload) {
      game_.enter(move->map, move->at);
    }
    game_.field.actors().spacing().placePlayerWithPartner(
        move->beside ? game_.field.actors().spacing().spotBeside(move->at) : move->at);
  }

  void report(std::uint64_t tick) {
    if (auto state = world_.report(game_.field, false, tick)) {
      REQUIRE(side_->send(*state));
    }
    if (auto npcs = world_.leadNpcs(game_.field, tick)) {
      REQUIRE(side_->send(*npcs));
    }
    auto view = game_.view(true);
    for (const CoopOutgoing& out : world_.share(view).out) {
      REQUIRE(side_->send(out.message));
    }
  }

  // What its screen draws on its map, as game.cpp picks it: the host's snapshot there, else the
  // map players the host relays.
  [[nodiscard]] std::optional<PresentedCoopWorld> shown(net::Millis now) const {
    const std::string& here = game_.field.terrain().mapId();
    auto presented = side_->hostView().presentedWorld(now);
    if (presented && presented->mapId == here) {
      return presented;
    }
    return side_->hostView().mapPlayersMap() == here ? side_->hostView().presentedMapPlayers(now)
                                                     : std::nullopt;
  }

  // The other players' bodies it draws, by owner.
  [[nodiscard]] std::vector<game::coop::PlayerId> drawn(net::Millis now) const {
    std::vector<game::coop::PlayerId> owners;
    if (const auto seen = shown(now)) {
      for (const PresentedCoopEntity& entity : seen->entities) {
        if (entity.role == game::coop::EntityRole::Player && entity.owner != world_.self()) {
          owners.push_back(entity.owner);
        }
      }
    }
    return owners;
  }

  // PlaySession::mirrorCoopNpcs with game.cpp's pick: the host's NPCs on its map, the lead's
  // elsewhere (none for the lead itself).
  void mirror(net::Millis now) {
    const std::string& here = game_.field.terrain().mapId();
    auto presented = side_->hostView().presentedWorld(now);
    std::optional<PresentedCoopWorld> lead;
    if ((!presented || presented->mapId != here) && !world_.session().leads(here)) {
      lead = side_->hostView().presentedLeadNpcs(now);
    }
    const PresentedCoopWorld* source = presented ? &*presented : nullptr;
    if (lead) {
      source = &*lead;
    }
    const bool sameMap = source != nullptr && source->mapId == here;
    (void)game_.mirror.show(
        game_.field.npcs(),
        {.world = sameMap ? source : nullptr, .mapSerial = game_.serial, .ready = true}, now);
  }

private:
  CoopRoamGame game_;
  CoopGuestWorld world_;
  CoopGameplayBridge* side_;
  bool stalled_ = false;
};

// The host and its two guests in free roam, ticked frame by frame in the order of the game loop
// (apps/game/src/game.cpp): the links carry, the guests take the host's moves, every field ticks,
// each side reports and shares, and every third frame the host sends its snapshot and the map
// players.
class FreeRoamRoom {
public:
  static constexpr net::Millis Frame{16};

  FreeRoamRoom() {
    host_.setRoam(game::coop::CoopRoam::Free);
    for (std::size_t index = 0; index < CoopRoamLinks::Guests; ++index) {
      const auto id = static_cast<game::coop::PlayerId>(index + 1);
      guests_.push_back(std::make_unique<CoopRoamGuest>(id, *links_.guestSides[index]));
      REQUIRE(host_.join("Guest", "gabumon", now_) == id);
      REQUIRE(hostGame_.field.actors().guests().addNearHost(id));
    }
  }

  [[nodiscard]] CoopHostWorld& host() { return host_; }
  [[nodiscard]] CoopRoamGame& hostGame() { return hostGame_; }
  [[nodiscard]] CoopRoamGuest& at(game::coop::PlayerId id) { return *guests_.at(id - 1U); }
  [[nodiscard]] net::Millis now() const { return now_; }

  // The host's own map change; the scene keeps a body for every guest (PlaySession adds them).
  void hostEnter(const std::string& mapId) {
    hostGame_.enter(mapId, {.position = {0.0F, 0.0F, 1500.0F}, .yaw = 0.0F});
    for (const auto& guest : guests_) {
      if (!hostGame_.field.actors().guests().player(guest->world().self())) {
        REQUIRE(hostGame_.field.actors().guests().addNearHost(guest->world().self()));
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
    hostGame_.field.tick(1.0F / 60.0F);
    for (const auto& guest : guests_) {
      if (!guest->stalled()) {
        guest->move();
        guest->game().field.tick(1.0F / 60.0F);
      }
    }
    sendHost(host_.tick(hostGame_.field, hostGame_.serial, std::nullopt, now_));
    for (const auto& guest : guests_) {
      if (!guest->stalled()) {
        guest->report(ticks_);
      }
    }
    auto hostView = hostGame_.view(false);
    sendHost(host_.share(hostView).out);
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
      for (const game::coop::Message& message :
           links_.hostSides[index]->drain(game::coop::MessageFeature::World)) {
        host_.receive(static_cast<game::coop::PlayerId>(index + 1), message, now_);
      }
      if (!guests_[index]->stalled()) {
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
    const std::string& mapId = hostGame_.field.terrain().mapId();
    auto snapshot = makeCoopSnapshot(hostGame_.field, mapId, ++worldTick_, 0, host_.away(mapId));
    REQUIRE(snapshot);
    for (const auto& side : links_.hostSides) {
      REQUIRE(side->sendHostSnapshot(*snapshot));
    }
    sendHost(host_.mapPlayers(now_));
  }

  CoopHostWorld host_{"Host", "agumon"};
  CoopRoamGame hostGame_;
  CoopRoamLinks links_;
  std::vector<std::unique_ptr<CoopRoamGuest>> guests_;
  net::Millis now_{0};
  std::uint64_t ticks_ = 0;
  std::uint32_t worldTick_ = 0;
};

} // namespace dwe::app::test
