#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/net/loopback.hpp>
#include <dwe/net/peer_link.hpp>
#include <dwe/net/signal.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop_connection.hpp"

// Co-op rooms in one process: the signaling server's pairing played by loopback networks.
namespace dwe::app::test {

class BorrowedPeer final : public net::PeerLink {
public:
  explicit BorrowedPeer(net::PeerLink& peer) : peer_{&peer} {}
  void send(net::Lane lane, std::span<const std::uint8_t> bytes) override {
    peer_->send(lane, bytes);
  }
  std::optional<net::Bytes> receive(net::Lane lane) override { return peer_->receive(lane); }
  void poll(net::Millis now) override { peer_->poll(now); }
  net::PeerState state() const override { return peer_->state(); }
  net::PeerFailure failure() const override { return peer_->failure(); }
  std::optional<net::Millis> lastHeard() const override { return peer_->lastHeard(); }
  std::string roomCode() const override { return peer_->roomCode(); }

private:
  net::PeerLink* peer_;
};

// A host's link in a room of more seats: it carries the room's token, as the signaling server's
// room message does.
class SeatedPeer final : public net::PeerLink {
public:
  // `waits`: a seat no guest reaches, as the server keeps one waiting in a full room.
  // `found`, when given: whether a guest reached the seat yet.
  explicit SeatedPeer(net::PeerLink& peer, std::vector<net::SeatsNotice>* notices = nullptr,
                      bool waits = false, std::function<bool()> found = {})
      : peer_{&peer}, notices_{notices}, waits_{waits}, found_{std::move(found)} {}
  void send(net::Lane lane, std::span<const std::uint8_t> bytes) override {
    peer_->send(lane, bytes);
  }
  std::optional<net::Bytes> receive(net::Lane lane) override { return peer_->receive(lane); }
  void poll(net::Millis now) override { peer_->poll(now); }
  net::PeerState state() const override { return peer_->state(); }
  net::PeerFailure failure() const override { return peer_->failure(); }
  std::optional<net::Millis> lastHeard() const override { return peer_->lastHeard(); }
  std::string roomCode() const override { return peer_->roomCode(); }
  std::string roomToken() const override { return "token"; }
  bool peerFound() const override { return found_ ? found_() : !waits_ && peer_->peerFound(); }
  void announceSeats(const net::SeatsNotice& notice) override {
    if (notices_ != nullptr) {
      notices_->push_back(notice);
    }
  }

private:
  net::PeerLink* peer_;
  std::vector<net::SeatsNotice>* notices_;
  bool waits_;
  std::function<bool()> found_;
};

inline game::coop::Identity coopTestIdentity() {
  return {.protocol = game::coop::ProtocolVersion, .gameVersion = "test", .contentHash = "content"};
}

inline CoopConnectionDesc
roomDesc(std::function<std::unique_ptr<net::PeerLink>(const std::optional<net::PublicHost>&)> host,
         std::function<std::unique_ptr<net::PeerLink>(std::string_view)> join) {
  return {.identity = coopTestIdentity(),
          .configurationError = {},
          .host = std::move(host),
          .join = std::move(join),
          .seat = {},
          .seats = 2,
          .compat = "coop-test-content",
          .signalServer = {},
          .open = {}};
}

// The seats of one room of four whose game goes on taking players (#356): every link the host
// opens is a loopback network of its own, and a guest joining takes the newest one no guest took
// yet (the signaling server pairs it with the host's waiting link).
struct LoopbackSeats {
  std::vector<std::unique_ptr<net::LoopbackNetwork>> networks;
  std::vector<bool> taken;
  std::vector<net::SeatsNotice> notices;
  net::Millis now{0};
  // Its seats wait for a guest one at a time, as the server's do.
  bool oneSeatWaits = false;
  // The network the last guest that joined took.
  std::optional<std::size_t> lastJoined;

  std::unique_ptr<net::PeerLink> hostSeat() {
    networks.push_back(std::make_unique<net::LoopbackNetwork>(net::LinkConditions{}));
    taken.push_back(false);
    // The new network's clock catches up with the room's (the links read their time from it).
    if (now.count() > 0) {
      networks.back()->advance(now);
    }
    if (!oneSeatWaits) {
      return std::make_unique<SeatedPeer>(networks.back()->link(0), &notices);
    }
    return std::make_unique<SeatedPeer>(
        networks.back()->link(0), &notices, false,
        [this, index = taken.size() - 1] { return static_cast<bool>(taken[index]); });
  }

  // The newest waiting seat, now taken; none when no seat waits.
  [[nodiscard]] std::optional<std::size_t> takeSeat() {
    for (std::size_t index = taken.size(); index-- > 0;) {
      if (!taken[index]) {
        taken[index] = true;
        return index;
      }
    }
    return std::nullopt;
  }

  std::unique_ptr<net::PeerLink> joinSeat() {
    const auto index = takeSeat();
    if (!index) {
      return nullptr;
    }
    lastJoined = index;
    return std::make_unique<BorrowedPeer>(networks[*index]->link(1));
  }

  // A host of four seats over these networks.
  CoopConnectionDesc hostDesc() {
    CoopConnectionDesc desc =
        roomDesc([this](const std::optional<net::PublicHost>&) { return hostSeat(); }, {});
    desc.seat = [this](std::string_view, std::string_view, int) { return hostSeat(); };
    desc.seats = 4;
    return desc;
  }

  CoopConnectionDesc guestDesc() {
    return roomDesc({}, [this](std::string_view) { return joinSeat(); });
  }

  void advance(net::Millis step) {
    now += step;
    for (auto& network : networks) {
      network->advance(step);
    }
  }
};

} // namespace dwe::app::test
