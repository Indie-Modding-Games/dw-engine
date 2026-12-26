#include <CoopLink.hpp>

namespace dwe::game::coop {

namespace {
constexpr net::Millis CommandTimeout{250};

template <class... Kinds>
bool holdsAny(const Message& message) {
  return (std::holds_alternative<Kinds>(message) || ...);
}

net::Lane laneFor(const Message& message) {
  if (holdsAny<Commands, Snapshot, ViewState, BattleFrame, PlayerState, SyncReport, MapPlayers,
               LeadNpcs>(message))
    return net::Lane::Unreliable;
  if (const auto* battle = std::get_if<LeadBattle>(&message);
      battle != nullptr && std::holds_alternative<BattleFrame>(battle->message))
    return net::Lane::Unreliable;
  return net::Lane::Reliable;
}

// What a guest may send the host. Whether a player's state is the guest's own is the authority's
// to judge (WorldAuthority::accept); the trades, duels and its training the host referees as that
// guest's.
bool hostReceives(const Message& message) {
  if (const auto* chunk = std::get_if<ProfileChunk>(&message))
    return chunk->kind == ProfilePayloadKind::GuestSave;
  return holdsAny<Commands, ViewState, PlayerState, Ready, SyncReport, PlayerName>(message) ||
         holdsAny<SpeciesBrought, SpeciesAnswer>(message) ||
         // What the guest's game changed of the shared world, and its takes (#357).
         holdsAny<WorldAsk, ItemClaim, PileAsk>(message) ||
         holdsAny<BattleAsk, BattleAction, BattleOffer>(message) ||
         holdsAny<TrainingStatus, PartnerForm, EventStatus, TrainingAsk, TrainingReport>(message) ||
         holdsAny<TradeAsk, TradeAnswer, TradeOffer, TradeConfirm, TradeCancel, TradeReply>(
             message) ||
         holdsAny<DuelAsk, DuelAnswer, DuelCancel>(message) ||
         // Free roam (#450): «Go to», and a map lead's NPCs and ground, taken only from the lead or
         // the player on that map (CoopHostWorld).
         holdsAny<TravelAsk, LeadNpcs, GroundItems, NpcsGone>(message);
}

// The shared world's state comes from the host only (#353): a guest that sends any of these loses
// its link.
bool guestReceives(const Message& message) {
  if (const auto* chunk = std::get_if<ProfileChunk>(&message))
    return chunk->kind == ProfilePayloadKind::HostSave;
  return holdsAny<JoinState, Snapshot, PlayerCorrection, Roster, Lobby, SyncWatch, PlayerName>(
             message) ||
         holdsAny<SpeciesBrought, SpeciesGaps>(message) ||
         holdsAny<WorldChange, WorldSync, GroundItems, ClaimAnswer, PoopPiles, PileAnswer>(
             message) ||
         // Free roam (#450): the players of a host-less map and a map's live edits.
         holdsAny<MapPlayers, MapEdits, LeadNpcs, NpcsGone, GroundTaken>(message) ||
         holdsAny<BattleBegin, BattleRefused, BattleFrame, BattleEnd>(message) ||
         holdsAny<TradeState, TradePrepare, TradeCommit, TradeRevert, TradeClosed>(message) ||
         holdsAny<DuelState, DuelClosed>(message) ||
         // The world's clock is the host's, and so is the word of who trains (#365).
         holdsAny<WorldClock, TrainingStatus, EventStatus, TrainingAnswer, TrainingTable>(message);
}

bool directionAllowed(Side receiver, const Message& message) {
  // Free roam (#450): a map lead's battle, between the lead and another guest through the host.
  if (holdsAny<Leave, LeadBattle>(message))
    return true;
  return receiver == Side::Host ? hostReceives(message) : guestReceives(message);
}
LinkFailure failureFor(RejectReason reason) {
  switch (reason) {
  case RejectReason::None:
    return LinkFailure::None;
  case RejectReason::ProtocolMismatch:
    return LinkFailure::ProtocolMismatch;
  case RejectReason::VersionMismatch:
    return LinkFailure::VersionMismatch;
  case RejectReason::ContentMismatch:
    return LinkFailure::ContentMismatch;
  case RejectReason::RoomFull:
    return LinkFailure::RoomFull;
  case RejectReason::Busy:
    return LinkFailure::Busy;
  case RejectReason::Closed:
    return LinkFailure::RoomClosed;
  }
  return LinkFailure::Damaged;
}
} // namespace

CoopLink::CoopLink(net::PeerLink& link, Side side, LinkSeat seat, LinkTimeouts timeouts)
    : LinkSeat{std::move(seat)}, link_{&link}, side_{side}, timeouts_{timeouts} {
  link.keepAliveWhileBusy(timeouts_.busy);
}

CoopLink CoopLink::host(net::PeerLink& link, Identity identity, std::string playerName,
                        LinkTimeouts timeouts, PlayerId guestId) {
  return CoopLink{link, Side::Host, LinkSeat{std::move(identity), std::move(playerName), guestId},
                  timeouts};
}

void CoopLink::assignGuest(PlayerId id) {
  if (side_ == Side::Host && phase() == LinkPhase::Connecting && validGuest(id)) {
    assign(id);
  }
}

CoopLink CoopLink::guest(net::PeerLink& link, Identity identity, std::string playerName,
                         LinkTimeouts timeouts, std::uint64_t rejoinKey) {
  CoopLink result{link, Side::Guest, LinkSeat{std::move(identity), std::move(playerName)},
                  timeouts};
  link.send(net::Lane::Reliable, encode(Message{result.hello(rejoinKey)}));
  return result;
}

void CoopLink::poll(net::Millis now) {
  now_ = now;
  link_->poll(now);
  for (const auto lane : {net::Lane::Reliable, net::Lane::Unreliable}) {
    while (auto bytes = link_->receive(lane)) {
      if (ended()) {
        continue;
      }
      auto decoded = decode(*bytes);
      if (!decoded || !*decoded) {
        fail(LinkFailure::Damaged);
        continue;
      }
      handle(**decoded);
    }
  }
  if (!ended())
    watch(now);
}

void CoopLink::watch(net::Millis now) {
  if (link_->state() == net::PeerState::Failed) {
    fail(LinkFailure::Disconnected);
    return;
  }
  if (link_->state() == net::PeerState::Open && !opened_)
    opened_ = now;
  if (!opened_)
    return;
  if (phase() == LinkPhase::Connecting && now - *opened_ >= timeouts_.answer) {
    fail(LinkFailure::NoAnswer);
    return;
  }
  if (phase() == LinkPhase::Ready) {
    const auto heard = link_->lastHeard();
    if (heard && now - *heard >= timeouts_.silence)
      fail(LinkFailure::Silence);
  }
}

void CoopLink::handle(const Message& message) {
  if (const auto* hello = std::get_if<Hello>(&message)) {
    if (side_ != Side::Host || phase() != LinkPhase::Connecting) {
      fail(LinkFailure::Damaged, true);
      return;
    }
    const Welcome answer = welcome(*hello);
    link_->send(net::Lane::Reliable, encode(Message{answer}));
    if (answer.accepted)
      enter(LinkPhase::Ready);
    else
      enter(LinkPhase::Rejected, failureFor(answer.reason));
    return;
  }
  if (const auto* welcome = std::get_if<Welcome>(&message)) {
    if (side_ != Side::Guest || phase() != LinkPhase::Connecting)
      fail(LinkFailure::Damaged);
    else if (!welcome->accepted)
      enter(LinkPhase::Rejected, failureFor(welcome->reason));
    else if (welcomed(*welcome))
      enter(LinkPhase::Ready);
    else
      fail(LinkFailure::Damaged);
    return;
  }
  if (const auto* leaveMessage = std::get_if<Leave>(&message)) {
    heardLeave(leaveMessage->reason);
    return;
  }
  if (const auto* name = std::get_if<PlayerName>(&message);
      name != nullptr && phase() == LinkPhase::Ready) {
    // The link's own other side: the host's name on a guest, the guest's on the host.
    if (side_ == Side::Host || name->player == HostPlayerId)
      rename(name->name);
    return;
  }
  if (phase() == LinkPhase::Ready && directionAllowed(side_, message))
    incoming_.push_back(message);
  else
    fail(LinkFailure::Damaged, true);
}

std::optional<Message> CoopLink::receive() {
  if (incoming_.empty())
    return std::nullopt;
  Message message = std::move(incoming_.front());
  incoming_.pop_front();
  return message;
}

core::Result<void> CoopLink::send(const Message& message) {
  if (phase() != LinkPhase::Ready)
    return core::fail("cooperative link is not ready");
  if (!directionAllowed(side_ == Side::Host ? Side::Guest : Side::Host, message))
    return core::fail("cooperative message is invalid for this side");
  const net::Lane lane = laneFor(message);
  const net::Bytes bytes = encode(message);
  const auto validated = decode(bytes);
  if (!validated || !validated->has_value())
    return core::fail("cooperative message does not satisfy the wire protocol");
  if (lane == net::Lane::Unreliable && bytes.size() + 1 > net::MaxDatagram)
    return core::fail("cooperative message exceeds the unreliable datagram limit");
  link_->send(lane, bytes);
  return {};
}

void CoopLink::leave(LeaveReason reason) {
  if (phase() == LinkPhase::Ready) {
    link_->send(net::Lane::Reliable, encode(Message{Leave{reason}}));
    link_->poll(now_);
  }
  enter(LinkPhase::Left);
}

void CoopLink::fail(LinkFailure failure, bool sendLeave) {
  if (sendLeave && phase() == LinkPhase::Ready) {
    link_->send(net::Lane::Reliable, encode(Message{Leave{LeaveReason::SessionEnded}}));
    link_->poll(now_);
  }
  enter(LinkPhase::Failed, failure);
}

bool RemoteCommandBuffer::push(const Commands& command, net::Millis receivedAt) {
  if (sequence_) {
    const std::uint32_t delta = command.sequence - *sequence_;
    if (delta == 0 || delta >= 0x80000000u)
      return false;
  }
  sequence_ = command.sequence;
  command_ = command.field;
  receivedAt_ = receivedAt;
  return true;
}

FieldCommand RemoteCommandBuffer::current(net::Millis now) const {
  if (!sequence_ || now - receivedAt_ > CommandTimeout)
    return {};
  return command_;
}

void RemoteCommandBuffer::reset() {
  sequence_.reset();
  command_ = {};
  receivedAt_ = net::Millis{0};
}

} // namespace dwe::game::coop
