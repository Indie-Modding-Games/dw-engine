#pragma once

#include <NetSignal.hpp>
#include <PeerLink.hpp>
#include <RtcSettings.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "rtc/RtcLinkFlow.hpp"

namespace dwe::net {

// A WebSocket to the signaling server (libdatachannel's client). A wss:// server's certificate
// must be valid for the URL's host and chain up to one of the trusted roots (PEM certificates;
// trustedSignalRoots() unless given), or the socket fails: nobody in between can pose as the
// server.
std::unique_ptr<SignalSocket> openWebSocket(const std::string& url);
std::unique_ptr<SignalSocket> openWebSocketTrusting(const std::string& url,
                                                    const std::string& trustedRoots);

// A peer link over WebRTC data channels (libdatachannel): the host makes a room on the signaling
// server and offers, the guest joins it with the room's code and answers, both trade their ICE
// candidates through the server, and once the two data channels are open the server's room is
// closed and everything goes peer to peer. The reliable lane is an ordered reliable channel
// ("control"), the unreliable one an unordered channel without retransmissions ("inputs"). The
// library's threads only fill a mailbox; everything else happens in poll(), on the caller's
// thread.
class RtcPeerLink final : public PeerLink {
public:
  // A listed room goes in the signaling server's public list, with what its host tells about it;
  // any other is reached by its code.
  static std::unique_ptr<RtcPeerLink> host(RtcSettings settings, const SocketOpener& open,
                                           const std::optional<PublicHost>& listing = std::nullopt);
  static std::unique_ptr<RtcPeerLink> join(RtcSettings settings, std::string_view code,
                                           const SocketOpener& open);
  // The host's next seat in its room `code` of more than two seats (the room's token, from the
  // first link's roomToken()): a link of its own that waits for the room's next guest. `taken`:
  // the guests the host holds now.
  static std::unique_ptr<RtcPeerLink> hostSeat(RtcSettings settings, std::string_view code,
                                               std::string_view token, int taken,
                                               const SocketOpener& open);
  void send(Lane lane, std::span<const std::uint8_t> message) override;
  std::optional<Bytes> receive(Lane lane) override;
  void poll(Millis now) override;
  [[nodiscard]] PeerState state() const override;
  [[nodiscard]] PeerFailure failure() const override;
  [[nodiscard]] std::optional<Millis> lastHeard() const override;
  [[nodiscard]] std::string roomCode() const override;
  [[nodiscard]] bool peerFound() const override;
  [[nodiscard]] std::string roomToken() const override;
  void announceSeats(const SeatsNotice& notice) override;
  void keepAliveWhileBusy(Millis limit) override;

private:
  RtcPeerLink(RtcSettings settings, bool hosting, std::unique_ptr<SignalClient> signal);

  std::unique_ptr<RtcLinkFlow> flow_;
};

} // namespace dwe::net
