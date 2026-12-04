#pragma once

// The co-op connection's rooms over loopback networks: a link that closes as WebRTC does, a
// host with four seats and a game that goes on taking players.

#include <dwe/net/loopback.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

#include "CoopLoopbackRoom.hpp"
#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/lobby/CoopConnection.hpp"

namespace dwe::app::test::coop_connection {

using namespace dwe::app::test;

// A room whose host's link, or whose guest's, is this end of a loopback network.
inline CoopConnectionDesc hostingOn(dwe::net::PeerLink& link) {
  return roomDesc(
      [&link](const std::optional<dwe::net::PublicHost>&) {
        return std::make_unique<BorrowedPeer>(link);
      },
      {});
}

inline CoopConnectionDesc joiningOn(dwe::net::PeerLink& link) {
  return roomDesc({}, [&link](std::string_view) { return std::make_unique<BorrowedPeer>(link); });
}

// The network and both rooms ticked 10 ms at a time until both connect, `ticks` at most.
inline void connectRooms(dwe::net::LoopbackNetwork& network, CoopConnection& host,
                         CoopConnection& guest, std::uint32_t ticks = 20) {
  for (std::uint32_t tick = 0; tick < ticks && (!host.connected() || !guest.connected()); ++tick) {
    network.advance(dwe::net::Millis{10});
    host.tick(network.now());
    guest.tick(network.now());
  }
}

// Closes its route when it goes, as a WebRTC link does.
class ClosingPeer final : public dwe::net::PeerLink {
public:
  ClosingPeer(dwe::net::LoopbackNetwork& network, std::size_t side)
      : network_{&network}, peer_{&network.link(side)} {}
  ClosingPeer(const ClosingPeer&) = delete;
  ClosingPeer& operator=(const ClosingPeer&) = delete;
  ClosingPeer(ClosingPeer&&) = delete;
  ClosingPeer& operator=(ClosingPeer&&) = delete;
  ~ClosingPeer() override { network_->cut(); }
  void send(dwe::net::Lane lane, std::span<const std::uint8_t> bytes) override {
    peer_->send(lane, bytes);
  }
  std::optional<dwe::net::Bytes> receive(dwe::net::Lane lane) override {
    return peer_->receive(lane);
  }
  void poll(dwe::net::Millis now) override { peer_->poll(now); }
  [[nodiscard]] dwe::net::PeerState state() const override { return peer_->state(); }
  [[nodiscard]] dwe::net::PeerFailure failure() const override { return peer_->failure(); }
  [[nodiscard]] std::optional<dwe::net::Millis> lastHeard() const override {
    return peer_->lastHeard();
  }
  [[nodiscard]] std::string roomCode() const override { return peer_->roomCode(); }

private:
  dwe::net::LoopbackNetwork* network_;
  dwe::net::PeerLink* peer_;
};

// A host with seats for four and three guests, each over a loopback network of its own (the
// signaling server pairs each guest with one of the host's links); the fourth network serves the
// seat the host keeps waiting once the room is full.
struct FourSeats {
  std::array<std::unique_ptr<dwe::net::LoopbackNetwork>, 4> networks;
  std::unique_ptr<CoopConnection> host;
  std::array<std::unique_ptr<CoopConnection>, 3> guests;
  std::vector<std::string> seatsAsked;
  std::vector<dwe::net::SeatsNotice> notices;

  FourSeats() {
    for (auto& network : networks) {
      network = std::make_unique<dwe::net::LoopbackNetwork>(dwe::net::LinkConditions{});
    }
    CoopConnectionDesc desc = roomDesc(
        [this](const std::optional<dwe::net::PublicHost>&) {
          return std::make_unique<SeatedPeer>(networks[0]->link(0));
        },
        {});
    desc.seat = [this](std::string_view code, std::string_view token, int taken) {
      seatsAsked.push_back(std::format("{}/{}/{}", code, token, taken));
      return std::make_unique<SeatedPeer>(
          networks[std::min(seatsAsked.size(), networks.size() - 1)]->link(0), &notices,
          seatsAsked.size() >= guests.size());
    };
    desc.seats = 4;
    host = std::make_unique<CoopConnection>(std::move(desc));
    for (std::size_t index = 0; index < guests.size(); ++index) {
      guests[index] =
          std::make_unique<CoopConnection>(roomDesc({}, [this, index](std::string_view) {
            return std::make_unique<BorrowedPeer>(networks[index]->link(1));
          }));
    }
  }

  void run(std::uint32_t ticks) {
    for (std::uint32_t tick = 0; tick < ticks; ++tick) {
      for (auto& network : networks) {
        network->advance(dwe::net::Millis{10});
      }
      const dwe::net::Millis now = networks[0]->now();
      host->tick(now);
      for (auto& guest : guests) {
        guest->tick(now);
      }
    }
  }
};

// A host with seats for four whose game goes on taking players (#356): every link the host opens
// is a loopback network of its own, and a guest joining takes the newest one no guest took yet
// (the signaling server pairs it with the host's waiting link).
struct PlayRoom {
  LoopbackSeats seats;
  std::unique_ptr<CoopConnection> host;
  std::vector<std::unique_ptr<CoopConnection>> guests;

  explicit PlayRoom(std::size_t players, bool oneSeatWaits = false) {
    seats.oneSeatWaits = oneSeatWaits;
    host = std::make_unique<CoopConnection>(seats.hostDesc());
    host->player().setPlayerName("Mika");
    for (std::size_t index = 0; index < players; ++index) {
      add(std::format("Guest{}", index + 1));
    }
  }

  // The far end of the host's waiting seat, for a guest link a test drives by hand.
  dwe::net::PeerLink& freeSeat() {
    const auto index = seats.takeSeat();
    REQUIRE(index.has_value());
    return seats.networks[index.value_or(0)]->link(1);
  }

  CoopConnection& add(std::string name) {
    guests.push_back(std::make_unique<CoopConnection>(seats.guestDesc()));
    guests.back()->player().setPlayerName(std::move(name));
    guests.back()->open();
    return *guests.back();
  }

  void run(std::uint32_t ticks, dwe::net::Millis step = dwe::net::Millis{10}) {
    for (std::uint32_t tick = 0; tick < ticks; ++tick) {
      seats.advance(step);
      host->tick(seats.now);
      for (auto& guest : guests) {
        guest->tick(seats.now);
      }
    }
  }

  // Hosts, lets the first guests in and starts the game.
  void start() {
    host->open();
    REQUIRE(host->host());
    for (auto& guest : guests) {
      REQUIRE(guest->join("TEST"));
      run(10);
    }
    run(10);
    REQUIRE(host->seating().guests().size() == guests.size());
    host->phase().markRoomPlaying();
    host->handover().handLinkToPlay();
  }
};

// A guest that joined again gets in and sits back on the first guest's seat, held for nobody now.
inline void checkBackOnFirstSeat(PlayRoom& room, CoopConnection& again) {
  room.run(20);
  REQUIRE(again.connected());
  CHECK(again.link()->localPlayer() == 1);
  CHECK(room.host->seating().held().empty());
}

// Starts the room, closes its game to new players and has a new player ask to join it.
inline CoopConnection& strangerAtClosedGame(PlayRoom& room) {
  room.start();
  room.host->phase().setOpenToNewPlayers(false);
  room.run(5);
  CoopConnection& stranger = room.add("Leo");
  REQUIRE(stranger.join("TEST"));
  return stranger;
}

} // namespace dwe::app::test::coop_connection
