#pragma once

#include <NetDatagram.hpp>

#include <atomic>
#include <cstdint>
#include <thread>

namespace dwe::net {

// Every this long the unreliable lane carries one byte, so the other peer knows this one is still
// there between battles (the versus link's silence timeout).
inline constexpr Millis RtcKeepAliveEvery{250};
inline constexpr std::uint8_t RtcKeepAliveByte = 0x00;

// The keepalives while the game is busy (PeerLink::keepAliveWhileBusy): a thread sends them on the
// unreliable lane while it is open (libdatachannel sends from any thread) and poll() has been away
// for a while but less than the limit, on the steady clock.
class RtcBusyKeeper {
public:
  RtcBusyKeeper() = default;
  ~RtcBusyKeeper() { stop(); }
  RtcBusyKeeper(const RtcBusyKeeper&) = delete;
  RtcBusyKeeper& operator=(const RtcBusyKeeper&) = delete;
  RtcBusyKeeper(RtcBusyKeeper&&) = delete;
  RtcBusyKeeper& operator=(RtcBusyKeeper&&) = delete;

  // Starts the thread (once) with this limit; zero or less only records it.
  void keepAliveWhileBusy(Millis limit);
  // poll() ran now.
  void polled();
  // The channel the keepalives go on, -1 for none.
  void useChannel(int channel) { channel_ = channel; }
  void stop();

private:
  void run(const std::stop_token& stop);

  std::atomic<std::int64_t> limit_{0};
  std::atomic<std::int64_t> polledAt_{0};
  std::atomic<int> channel_{-1};
  std::jthread thread_;
};

} // namespace dwe::net
