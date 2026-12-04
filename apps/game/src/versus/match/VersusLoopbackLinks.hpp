#pragma once

#include <dwe/net/peer_link.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace dwe::app {

// One end of the loopback network, which the network keeps; the flow owns this handle to it.
class BorrowedLink : public net::PeerLink {
public:
  explicit BorrowedLink(net::PeerLink& peer) : peer_{&peer} {}
  void send(net::Lane lane, std::span<const std::uint8_t> message) override {
    peer_->send(lane, message);
  }
  std::optional<net::Bytes> receive(net::Lane lane) override { return peer_->receive(lane); }
  void poll(net::Millis now) override { peer_->poll(now); }
  [[nodiscard]] net::PeerState state() const override { return peer_->state(); }
  [[nodiscard]] net::PeerFailure failure() const override { return peer_->failure(); }
  [[nodiscard]] std::optional<net::Millis> lastHeard() const override { return peer_->lastHeard(); }
  [[nodiscard]] std::string roomCode() const override { return peer_->roomCode(); }

protected:
  [[nodiscard]] const net::PeerLink& borrowed() const { return *peer_; }

private:
  net::PeerLink* peer_;
};

// No room but this machine's own: joining one fails as a wrong code does.
class NoRoomLink final : public net::PeerLink {
public:
  void send(net::Lane /*lane*/, std::span<const std::uint8_t> /*message*/) override {}
  std::optional<net::Bytes> receive(net::Lane /*lane*/) override { return std::nullopt; }
  void poll(net::Millis /*now*/) override {}
  [[nodiscard]] net::PeerState state() const override { return net::PeerState::Failed; }
  [[nodiscard]] net::PeerFailure failure() const override { return net::PeerFailure::WrongCode; }
  [[nodiscard]] std::optional<net::Millis> lastHeard() const override { return std::nullopt; }
};

} // namespace dwe::app
