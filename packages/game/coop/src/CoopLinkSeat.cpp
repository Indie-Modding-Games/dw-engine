#include <CoopLinkSeat.hpp>

namespace dwe::game::coop {

namespace {
// A link welcomes one guest; the guest only checks that its welcome names a session.
constexpr std::uint64_t WelcomedSession = 1;

RejectReason identityMismatch(const Identity& expected, const Identity& actual) {
  if (expected.protocol != actual.protocol)
    return RejectReason::ProtocolMismatch;
  if (expected.gameVersion != actual.gameVersion)
    return RejectReason::VersionMismatch;
  if (expected.contentHash != actual.contentHash)
    return RejectReason::ContentMismatch;
  return RejectReason::None;
}

RejectReason helloMismatch(const Identity& identity, const std::string& catalogHash,
                           const Hello& hello) {
  const RejectReason reason = identityMismatch(identity, hello.identity);
  if (reason == RejectReason::None && !catalogHash.empty() && !hello.catalogHash.empty() &&
      catalogHash != hello.catalogHash)
    return RejectReason::ContentMismatch;
  return reason;
}
} // namespace

LinkSeat::LinkSeat(Identity identity, std::string catalogHash, std::string playerName,
                   PlayerId guestId)
    : identity_{std::move(identity)}, catalogHash_{std::move(catalogHash)},
      playerName_{std::move(playerName)}, guestId_{validGuest(guestId) ? guestId : GuestPlayerId} {}

Hello LinkSeat::hello(std::uint64_t rejoinKey) const {
  return Hello{.identity = identity_,
               .playerName = playerName_,
               .rejoinKey = rejoinKey,
               .catalogHash = catalogHash_};
}

Welcome LinkSeat::welcome(const Hello& hello) {
  RejectReason reason = helloMismatch(identity_, catalogHash_, hello);
  if (reason == RejectReason::None && admission_) {
    // The room decides the seat (#356): a returning guest's own, a new one's, or a refusal.
    const Admission admission = admission_(hello);
    reason = admission.refused;
    if (reason == RejectReason::None && validGuest(admission.id)) {
      guestId_ = admission.id;
      seatKey_ = admission.seatKey;
    } else if (reason == RejectReason::None) {
      reason = RejectReason::RoomFull;
    }
  }
  const bool accepted = reason == RejectReason::None;
  if (accepted) {
    remote_.player = guestId_;
    remote_.name = hello.playerName;
  }
  return Welcome{.identity = identity_,
                 .accepted = accepted,
                 .assignedPlayer = guestId_,
                 .reason = reason,
                 .sessionId = accepted ? WelcomedSession : 0,
                 .hostName = accepted ? playerName_ : std::string{},
                 .seatKey = accepted ? seatKey_ : 0};
}

bool LinkSeat::welcomed(const Welcome& welcome) {
  if (identityMismatch(identity_, welcome.identity) != RejectReason::None ||
      !validGuest(welcome.assignedPlayer) || welcome.sessionId == 0)
    return false;
  remote_.player = HostPlayerId;
  localPlayer_ = welcome.assignedPlayer;
  remote_.name = welcome.hostName;
  seatKey_ = welcome.seatKey;
  return true;
}

} // namespace dwe::game::coop
