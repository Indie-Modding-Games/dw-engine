#pragma once

#include <CoopLinkSeat.hpp>
#include <CoopLinkStatus.hpp>
#include <CoopProtocol.hpp>
#include <PeerLink.hpp>

#include <deque>
#include <optional>
#include <string>

namespace dwe::game::coop {

enum class Side : std::uint8_t { Host, Guest };

struct LinkTimeouts {
  net::Millis answer{10000};
  net::Millis silence{8000};
  // How long a side busy with a long load (it does not poll) keeps its line alive anyway
  // (net::PeerLink::keepAliveWhileBusy), so the others wait for it instead of dropping it after
  // `silence`; past it, the game counts as hung and the silence decides.
  net::Millis busy{90000};
};

// Owns the coop handshake and moves protocol messages across the engine's reliable/unreliable
// lanes. World and save interpretation stay in the app/session layer.
class CoopLink : private LinkSeat, private LinkStatus {
public:
  // `playerName`: the host's name (its online profile), told to the guest in the welcome.
  // `guestId`: the player id the host's registry gives the guest on this link (one link per guest).
  // `catalogHash`: this side's species catalog (Hello::catalogHash); empty compares with nothing.
  static CoopLink host(net::PeerLink& link, Identity identity, std::string playerName = {},
                       LinkTimeouts timeouts = {}, PlayerId guestId = GuestPlayerId,
                       std::string catalogHash = {});
  // `rejoinKey`: the seat key of the room the guest dropped from, when it comes back (0: new).
  static CoopLink guest(net::PeerLink& link, Identity identity, std::string playerName,
                        LinkTimeouts timeouts = {}, std::uint64_t rejoinKey = 0,
                        std::string catalogHash = {});

  void poll(net::Millis now);
  using LinkSeat::admit;
  using LinkSeat::guestId;
  using LinkSeat::localPlayer;
  using LinkSeat::remoteName;
  using LinkSeat::remotePlayer;
  using LinkSeat::seatKey;
  using LinkStatus::failure;
  using LinkStatus::leaveReason;
  using LinkStatus::phase;
  // On the host, while it waits for its guest's hello: the id that guest gets (LinkSeat::guestId).
  void assignGuest(PlayerId id);
  [[nodiscard]] std::optional<Message> receive();
  core::Result<void> send(const Message& message);
  void leave(LeaveReason reason = LeaveReason::Quit);

private:
  CoopLink(net::PeerLink& link, Side side, LinkSeat seat, LinkTimeouts timeouts);
  void handle(const Message& message);
  void watch(net::Millis now);
  void fail(LinkFailure failure, bool sendLeave = false);

  net::PeerLink* link_;
  Side side_;
  LinkTimeouts timeouts_;
  std::deque<Message> incoming_;
  net::Millis now_{0};
  std::optional<net::Millis> opened_;
};

// Keeps the newest command the host has accepted. Sequence ordering uses the standard half-range
// comparison so uint32 sequence rollover is well-defined. Stale commands become neutral.
class RemoteCommandBuffer {
public:
  [[nodiscard]] bool push(const Commands& command, net::Millis receivedAt);
  [[nodiscard]] FieldCommand current(net::Millis now) const;
  [[nodiscard]] std::optional<std::uint32_t> sequence() const { return sequence_; }
  void reset();

private:
  std::optional<std::uint32_t> sequence_;
  FieldCommand command_;
  net::Millis receivedAt_{0};
};

} // namespace dwe::game::coop
