#include "rtc/RtcLinkFlow.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

namespace dwe::net {

namespace {

constexpr std::size_t laneIndex(Lane lane) {
  return lane == Lane::Reliable ? 0 : 1;
}

// The servers the peer connection uses: the game's own, then the relays the signaling server handed
// out; relay only keeps the relays (turn:) alone.
std::vector<std::string> iceServersFor(const RtcSettings& settings, const SignalClient* signal) {
  std::vector<std::string> all = settings.iceServers;
  if (signal != nullptr) {
    std::ranges::move(relayUrls(signal->iceServers()), std::back_inserter(all));
  }
  if (settings.relayOnly) {
    std::erase_if(all, [](const std::string& url) { return !url.starts_with("turn:"); });
  }
  return all;
}

} // namespace

RtcLinkFlow::RtcLinkFlow(RtcSettings settings, bool hosting, std::unique_ptr<SignalClient> signal)
    : settings_{std::move(settings)}, signal_{std::move(signal)},
      route_{RtcRoute{.relayOnly = settings_.relayOnly, .hosting = hosting}} {
  if (!signal_) {
    fail(PeerFailure::NoServer);
  }
}

void RtcLinkFlow::fail(PeerFailure why) {
  if (status_.failed()) {
    return;
  }
  route_.forgetBusyLane();
  status_.fail(why);
}

void RtcLinkFlow::send(Lane lane, std::span<const std::uint8_t> message) {
  if (status_.failed()) {
    return;
  }
  if (status_.state() != PeerState::Open) {
    if (lane == Lane::Reliable) {
      lanes_.hold(message);
    }
    return;
  }
  sendNow(laneIndex(lane), message);
}

std::optional<Bytes> RtcLinkFlow::receive(Lane lane) {
  return lanes_.receive(laneIndex(lane));
}

void RtcLinkFlow::sendNow(std::size_t lane, std::span<const std::uint8_t> message) {
  if (route_.send(lane, message) && lane == 0) {
    fail(route_.everConnected() ? PeerFailure::Closed : PeerFailure::NoRoute);
  }
}

bool RtcLinkFlow::openRoute(Millis now) {
  const std::vector<std::string> servers = iceServersFor(settings_, signal_.get());
  if (settings_.relayOnly && servers.empty()) {
    core::logWarning("versus: relay only, and the signaling server handed out no relay");
    fail(PeerFailure::NoRelay);
    return false;
  }
  core::logInfo("versus: opening the route with {} ICE servers{}", servers.size(),
                settings_.relayOnly ? " (relay only)" : "");
  if (!route_.open(servers, now)) {
    fail(PeerFailure::NoRoute);
    return false;
  }
  return true;
}

void RtcLinkFlow::poll(Millis now) {
  route_.polled();
  if (status_.failed() || !signal_) {
    return;
  }
  signal_->poll();
  if (status_.state() != PeerState::Open && signal_->failure()) {
    fail(*signal_->failure());
    return;
  }
  if (signal_->paired() && !route_.openedAt() && !openRoute(now)) {
    return;
  }
  while (std::optional<std::string> text = signal_->receive()) {
    route_.takeSignal(*text);
  }
  if (route_.openedAt()) {
    advance(route_.poll(), now);
  }
}

void RtcLinkFlow::advance(RtcArrivals arrivals, Millis now) {
  for (const std::string& data : arrivals.toRelay) {
    signal_->relay(data);
  }
  lanes_.deliver(arrivals.messages, now);
  if (status_.state() == PeerState::Connecting) {
    advanceConnecting(arrivals, now);
  } else if (status_.state() == PeerState::Open) {
    advanceOpen(arrivals, now);
  }
}

void RtcLinkFlow::advanceConnecting(const RtcArrivals& arrivals, Millis now) {
  if (arrivals.open[0] && arrivals.open[1]) {
    status_.open();
    route_.keepBusyLaneAlive();
    lanes_.heard(now);
    signal_->finish();
    for (const Bytes& message : lanes_.takeHeld()) {
      sendNow(0, message);
    }
  } else if (arrivals.failed) {
    fail(PeerFailure::NoRoute);
  } else if (route_.openedAt() && now - *route_.openedAt() >= settings_.connectTimeout) {
    fail(route_.everConnected() ? PeerFailure::TimedOut : PeerFailure::NoRoute);
  }
}

void RtcLinkFlow::advanceOpen(const RtcArrivals& arrivals, Millis now) {
  // A route that is only disconnected may come back; the versus link's silence timeout decides.
  if (arrivals.channelClosed || arrivals.failed || arrivals.closed) {
    fail(PeerFailure::Closed);
    return;
  }
  if (lanes_.keepAliveDue(now)) {
    const std::array<std::uint8_t, 1> keepAlive{RtcKeepAliveByte};
    sendNow(1, keepAlive);
  }
}

} // namespace dwe::net
