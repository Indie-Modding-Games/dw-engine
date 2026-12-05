#pragma once

#include <NetDatagram.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>

namespace dwe::net {

// How far the peer connection got (libdatachannel's rtcState).
enum class RtcRouteState : std::uint8_t {
  New,
  Connecting,
  Connected,
  Disconnected,
  Failed,
  Closed
};

// What libdatachannel's threads hand over to the caller's thread: they only fill it, under its
// mutex, and the caller's poll() empties it.
class RtcMailbox {
public:
  // Everything that came since the last drain.
  struct Drained {
    std::deque<std::string> toRelay;
    std::deque<int> arrivedChannels;
    std::array<std::deque<Bytes>, 2> messages;
    std::array<bool, 2> open{};
    bool channelClosed = false;
    RtcRouteState route = RtcRouteState::New;
  };

  RtcMailbox() = default;
  RtcMailbox(const RtcMailbox&) = delete;
  RtcMailbox& operator=(const RtcMailbox&) = delete;
  RtcMailbox(RtcMailbox&&) = delete;
  RtcMailbox& operator=(RtcMailbox&&) = delete;
  ~RtcMailbox() = default;

  // Points the peer connection's callbacks here.
  void attachConnection(int connection);
  // Points a data channel's callbacks here; it is a lane's (0 reliable, 1 unreliable).
  void attachChannel(int channel, std::size_t lane);
  Drained drain();

private:
  friend struct RtcCallbacks;

  // The user pointer of a data channel: its mailbox and its lane.
  struct LaneBox {
    RtcMailbox* mailbox = nullptr;
    std::size_t lane = 0;
  };

  std::mutex mutex_;
  std::deque<std::string> toRelay_;
  std::deque<int> arrivedChannels_;
  std::array<std::deque<Bytes>, 2> messages_;
  std::array<bool, 2> open_{};
  bool channelClosed_ = false;
  RtcRouteState route_ = RtcRouteState::New;
  std::array<LaneBox, 2> lanes_{LaneBox{this, 0}, LaneBox{this, 1}};
};

} // namespace dwe::net
