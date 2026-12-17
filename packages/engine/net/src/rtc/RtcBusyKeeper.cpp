#include "rtc/RtcBusyKeeper.hpp"

#include <rtc/rtc.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stop_token>

namespace dwe::net {

namespace {

// How long poll() must have been away before the keepalives go from a thread of their own.
constexpr Millis KeeperBusyAfter{500};

// A clock of its own for the busy keepalives: the thread cannot read the game's.
Millis steadyNow() {
  return std::chrono::duration_cast<Millis>(std::chrono::steady_clock::now().time_since_epoch());
}

} // namespace

void RtcBusyKeeper::keepAliveWhileBusy(Millis limit) {
  limit_ = limit.count();
  polled();
  if (limit <= Millis{0} || thread_.joinable()) {
    return;
  }
  thread_ = std::jthread{[this](const std::stop_token& stop) { run(stop); }};
}

void RtcBusyKeeper::polled() {
  polledAt_ = steadyNow().count();
}

void RtcBusyKeeper::stop() {
  channel_ = -1;
  if (thread_.joinable()) {
    thread_.request_stop();
    thread_.join();
  }
}

void RtcBusyKeeper::run(const std::stop_token& stop) {
  std::mutex mutex;
  std::condition_variable_any wake;
  while (!stop.stop_requested()) {
    {
      std::unique_lock lock{mutex};
      (void)wake.wait_for(lock, stop, RtcKeepAliveEvery, [] { return false; });
    }
    const int channel = channel_.load();
    const Millis away = steadyNow() - Millis{polledAt_.load()};
    if (!stop.stop_requested() && channel >= 0 && away >= KeeperBusyAfter &&
        away < Millis{limit_.load()}) {
      const char keepAlive = static_cast<char>(RtcKeepAliveByte);
      rtcSendMessage(channel, &keepAlive, 1);
    }
  }
}

} // namespace dwe::net
