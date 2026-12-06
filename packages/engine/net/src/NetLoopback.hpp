#pragma once

#include <NetDatagram.hpp>
#include <PeerLink.hpp>

#include <array>
#include <cstdint>
#include <memory>

#include "loopback/LoopbackWire.hpp"

namespace dwe::net {

class ChannelPeerLink;

// Two peers in one process joined by a simulated network with its own clock: a datagram sent at
// time t arrives once the clock reaches t plus its delay. The same seed and the same calls play
// the same way.
class LoopbackNetwork {
public:
  explicit LoopbackNetwork(LinkConditions conditions, std::uint32_t seed = 1);
  ~LoopbackNetwork();
  LoopbackNetwork(const LoopbackNetwork&) = delete;
  LoopbackNetwork& operator=(const LoopbackNetwork&) = delete;
  LoopbackNetwork(LoopbackNetwork&&) = delete;
  LoopbackNetwork& operator=(LoopbackNetwork&&) = delete;

  // The datagram link of peer 0 or 1; it lives as long as the network.
  [[nodiscard]] DatagramLink& peer(std::size_t side);
  // The peer link of peer 0 or 1 over its datagram link (ChannelPeerLink), with a made-up room
  // code; it lives as long as the network.
  [[nodiscard]] PeerLink& link(std::size_t side);
  // Moves the clock on; the datagrams due by then can be received. A peer link asked to keep the
  // line alive while busy (PeerLink::keepAliveWhileBusy) and not polled for a moment is serviced
  // here, as a transport's own threads would; its poll() clock must be this one.
  void advance(Millis elapsed);
  [[nodiscard]] Millis now() const { return now_; }
  // Cuts the link: from now on nothing arrives either way (a peer that leaves without a word).
  void cut() { wire_.cut(); }
  // Datagrams sent and lost so far.
  [[nodiscard]] std::size_t sent() const { return wire_.sent(); }
  [[nodiscard]] std::size_t lost() const { return wire_.lost(); }

private:
  class End;

  LoopbackWire wire_;
  Millis now_{0};
  std::array<std::unique_ptr<End>, 2> ends_;
  std::array<std::unique_ptr<ChannelPeerLink>, 2> links_;
};

} // namespace dwe::net
