#pragma once

#include <NetSignal.hpp>
#include <PeerLink.hpp>
#include <RtcSettings.hpp>

#include <memory>
#include <optional>
#include <span>

#include "rtc/RtcConnection.hpp"
#include "rtc/RtcLanes.hpp"
#include "rtc/RtcLinkStatus.hpp"

namespace dwe::net {

// How a WebRTC link goes from the signaling server to an open route: it waits for the other peer on
// the signaling socket, opens the peer connection, trades descriptions and candidates through the
// server, and once both data channels are open leaves the server and runs peer to peer. All of it
// happens in poll(), on the caller's thread.
class RtcLinkFlow {
public:
  // Without a signal client (no server is set up) the link fails with NoServer.
  RtcLinkFlow(RtcSettings settings, bool hosting, std::unique_ptr<SignalClient> signal);

  void send(Lane lane, std::span<const std::uint8_t> message);
  std::optional<Bytes> receive(Lane lane);
  void poll(Millis now);

  [[nodiscard]] const RtcLinkStatus& status() const { return status_; }
  [[nodiscard]] const RtcLanes& lanes() const { return lanes_; }
  [[nodiscard]] const SignalClient* signal() const { return signal_.get(); }
  [[nodiscard]] SignalClient* signal() { return signal_.get(); }
  [[nodiscard]] RtcConnection& route() { return route_; }

private:
  void fail(PeerFailure why);
  bool openRoute(Millis now);
  void advance(RtcArrivals arrivals, Millis now);
  void advanceConnecting(const RtcArrivals& arrivals, Millis now);
  void advanceOpen(const RtcArrivals& arrivals, Millis now);
  void sendNow(std::size_t lane, std::span<const std::uint8_t> message);

  RtcSettings settings_;
  std::unique_ptr<SignalClient> signal_;
  RtcConnection route_;
  RtcLinkStatus status_;
  RtcLanes lanes_;
};

} // namespace dwe::net
