#pragma once

#include <NetDatagram.hpp>

#include <array>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "rtc/RtcBusyKeeper.hpp"
#include "rtc/RtcHandle.hpp"
#include "rtc/RtcMailbox.hpp"

namespace dwe::net {

// What the route's threads handed over since the last poll.
struct RtcArrivals {
  // The descriptions and candidates for the other peer, as JSON texts.
  std::deque<std::string> toRelay;
  std::array<std::deque<Bytes>, 2> messages;
  std::array<bool, 2> open{};
  bool channelClosed = false;
  bool failed = false;
  bool closed = false;
};

// How the peer connection is made: relay only keeps the traffic off a direct route, the host makes
// the data channels and the guest takes the ones that arrive.
struct RtcRoute {
  bool relayOnly = false;
  bool hosting = false;
};

// The WebRTC peer connection and its two data channels (libdatachannel's C API). The library's
// threads only fill a mailbox; poll() empties it on the caller's thread.
class RtcConnection {
public:
  explicit RtcConnection(RtcRoute route) : route_{route} {}

  // Makes the peer connection (and, for the host, the channels) through these ICE servers; false
  // when the library refuses.
  bool open(const std::vector<std::string>& iceServers, Millis now);
  [[nodiscard]] const std::optional<Millis>& openedAt() const { return openedAt_; }
  // A description or candidate the other peer relayed.
  void takeSignal(const std::string& text);
  RtcArrivals poll();
  // Sends on a lane; true when the library refused it. Nothing happens before the channel exists.
  bool send(std::size_t lane, std::span<const std::uint8_t> message);
  [[nodiscard]] bool everConnected() const { return everConnected_; }

  // The keepalives while the game is busy (PeerLink::keepAliveWhileBusy); they go on the unreliable
  // lane.
  void keepAliveWhileBusy(Millis limit) { keeper_.keepAliveWhileBusy(limit); }
  void polled() { keeper_.polled(); }
  void keepBusyLaneAlive() { keeper_.useChannel(channels_.at(1).id()); }
  void forgetBusyLane() { keeper_.useChannel(-1); }

private:
  void watch(int channel);

  RtcRoute route_;
  RtcMailbox mailbox_;
  RtcHandle connection_{RtcHandle::Kind::PeerConnection};
  std::array<RtcHandle, 2> channels_{RtcHandle{RtcHandle::Kind::DataChannel},
                                     RtcHandle{RtcHandle::Kind::DataChannel}};
  std::optional<Millis> openedAt_;
  bool everConnected_ = false;
  RtcBusyKeeper keeper_;
};

} // namespace dwe::net
