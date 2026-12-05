#include <RtcPeerLink.hpp>

#include <functional>
#include <utility>

namespace dwe::net {

namespace {

// The signaling socket to the URL `urlOn` makes for the server; none when no server is set up.
std::unique_ptr<SignalClient>
signalTo(const RtcSettings& settings, const SocketOpener& open,
         const std::function<std::string(const std::string&)>& urlOn) {
  if (settings.signalServer.empty()) {
    return nullptr;
  }
  return std::make_unique<SignalClient>(open(urlOn(settings.signalServer)));
}

} // namespace

RtcPeerLink::RtcPeerLink(RtcSettings settings, bool hosting, std::unique_ptr<SignalClient> signal)
    : flow_{std::make_unique<RtcLinkFlow>(std::move(settings), hosting, std::move(signal))} {}

std::unique_ptr<RtcPeerLink> RtcPeerLink::host(RtcSettings settings, const SocketOpener& open,
                                               const std::optional<PublicHost>& listing) {
  auto signal = signalTo(settings, open, [&](const std::string& server) {
    return listing ? hostUrl(server, *listing, settings.seats)
                   : hostUrl(server, false, settings.seats);
  });
  return std::unique_ptr<RtcPeerLink>{
      new RtcPeerLink{std::move(settings), true, std::move(signal)}};
}

std::unique_ptr<RtcPeerLink> RtcPeerLink::hostSeat(RtcSettings settings, std::string_view code,
                                                   std::string_view token, int taken,
                                                   const SocketOpener& open) {
  auto signal = signalTo(settings, open, [&](const std::string& server) {
    return seatUrl(server, code, token, taken);
  });
  return std::unique_ptr<RtcPeerLink>{
      new RtcPeerLink{std::move(settings), true, std::move(signal)}};
}

std::unique_ptr<RtcPeerLink> RtcPeerLink::join(RtcSettings settings, std::string_view code,
                                               const SocketOpener& open) {
  auto signal =
      signalTo(settings, open, [&](const std::string& server) { return joinUrl(server, code); });
  return std::unique_ptr<RtcPeerLink>{
      new RtcPeerLink{std::move(settings), false, std::move(signal)}};
}

void RtcPeerLink::announceSeats(const SeatsNotice& notice) {
  if (SignalClient* signal = flow_->signal(); signal != nullptr && !signal->paired()) {
    signal->tellSeats(notice);
  }
}

void RtcPeerLink::send(Lane lane, std::span<const std::uint8_t> message) {
  flow_->send(lane, message);
}

std::optional<Bytes> RtcPeerLink::receive(Lane lane) {
  return flow_->receive(lane);
}

void RtcPeerLink::keepAliveWhileBusy(Millis limit) {
  flow_->route().keepAliveWhileBusy(limit);
}

void RtcPeerLink::poll(Millis now) {
  flow_->poll(now);
}

PeerState RtcPeerLink::state() const {
  return flow_->status().state();
}

PeerFailure RtcPeerLink::failure() const {
  return flow_->status().failure();
}

std::optional<Millis> RtcPeerLink::lastHeard() const {
  return flow_->lanes().lastHeard();
}

std::string RtcPeerLink::roomCode() const {
  const SignalClient* signal = flow_->signal();
  return signal != nullptr ? signal->roomCode() : std::string{};
}

std::string RtcPeerLink::roomToken() const {
  const SignalClient* signal = flow_->signal();
  return signal != nullptr ? signal->roomToken() : std::string{};
}

bool RtcPeerLink::peerFound() const {
  const SignalClient* signal = flow_->signal();
  return flow_->status().state() == PeerState::Open || (signal != nullptr && signal->paired());
}

} // namespace dwe::net
