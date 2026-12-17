#include "coop/lobby/CoopConnection.hpp"

#include <NetSignal.hpp>

#include <algorithm>
#include <charconv>
#include <format>
#include <utility>

namespace dwe::app {
namespace {

bool refuse(CoopConnectionState& s, std::string error) {
  s.view = CoopConnectionView::Error;
  s.error = std::move(error);
  return false;
}

// Sends a ready link's goodbye and keeps its transport until it went out.
void sayGoodbye(CoopConnectionState& s, std::unique_ptr<net::PeerLink> peer,
                std::unique_ptr<game::coop::CoopLink> link) {
  link->leave();
  s.notices.leaving.push_back(
      {.peer = std::move(peer), .link = std::move(link), .until = s.now + CoopLeaveFlush});
}

void resetForHost(CoopConnectionState& s) {
  s.link.reset();
  ++s.generation;
  s.peer.reset();
  CoopHostSeating& seating = s.seating;
  seating.seats.clear();
  seating.code.clear();
  seating.token.clear();
  seating.guestEverIn = false;
  seating.announced = {};
  seating.due = false;
  seating.playing = false;
  seating.departed.clear();
  seating.retryAt = net::Millis{0};
  s.hosting = true;
  seating.open = true;
  s.error.clear();
}

void tickGuest(CoopConnectionState& s, net::Millis now) {
  s.link->poll(now);
  if (s.notices.room && s.peer != nullptr) {
    s.notices.room->observe(*s.peer);
  }
  const auto phase = s.link->phase();
  if (phase == game::coop::LinkPhase::Ready) {
    if (s.view != CoopConnectionView::Connected && s.link->seatKey() != 0 &&
        !connectionCode(s).empty()) {
      // Its seat in this room, to come back to after a drop.
      s.player.ticket = CoopSeatTicket{.code = connectionCode(s), .key = s.link->seatKey()};
    }
    s.view = CoopConnectionView::Connected;
  } else if (phase == game::coop::LinkPhase::Rejected || phase == game::coop::LinkPhase::Failed ||
             phase == game::coop::LinkPhase::Left) {
    s.error = linkEndReason(s.peer.get(), *s.link);
    s.view = CoopConnectionView::Error;
    closeRoom(s, s.error);
  }
}

bool lobbyCodeCharacter(char value) {
  return (value >= '0' && value <= '9') || (value >= 'a' && value <= 'z') ||
         (value >= 'A' && value <= 'Z');
}

} // namespace

std::string_view linkFailureName(game::coop::LinkFailure failure) {
  using Failure = game::coop::LinkFailure;
  switch (failure) {
  case Failure::None:
    return {};
  case Failure::NoAnswer:
    return "no_answer";
  case Failure::Silence:
    return "silence";
  case Failure::ProtocolMismatch:
    return "protocol_mismatch";
  case Failure::VersionMismatch:
    return "version_mismatch";
  case Failure::ContentMismatch:
    return "content_mismatch";
  case Failure::RoomFull:
    return "room_full";
  case Failure::Busy:
    return "busy";
  case Failure::RoomClosed:
    return "room_closed";
  case Failure::Damaged:
    return "damaged";
  case Failure::Disconnected:
    return "disconnected";
  }
  return "unknown";
}

std::string_view peerFailureName(net::PeerFailure failure) {
  switch (failure) {
  case net::PeerFailure::None:
    return {};
  case net::PeerFailure::NoServer:
    return "no_server";
  case net::PeerFailure::ServerUnreachable:
    return "server_unreachable";
  case net::PeerFailure::WrongCode:
    return "wrong_code";
  case net::PeerFailure::RoomFull:
    return "room_full";
  case net::PeerFailure::TimedOut:
    return "signal_timeout";
  case net::PeerFailure::NoRoute:
    return "no_direct_route";
  case net::PeerFailure::Closed:
    return "connection_closed";
  case net::PeerFailure::Refused:
    return "server_refused";
  case net::PeerFailure::NoRelay:
    return "no_relay";
  }
  return "unknown";
}
std::string linkEndReason(const net::PeerLink* peer, const game::coop::CoopLink& link) {
  std::string error =
      peer != nullptr ? std::string{peerFailureName(peer->failure())} : std::string{};
  if (error.empty())
    error = std::string{linkFailureName(link.failure())};
  if (error.empty() && link.phase() == game::coop::LinkPhase::Rejected)
    error = "rejected";
  return error;
}

CoopConnectionState::~CoopConnectionState() {
  closeConnection(*this);
}

void CoopConnection::open() {
  close();
  state_.view = View::Menu;
}

void beginRoom(CoopConnectionState& s, net::RoomSessionDesc desc) {
  auto& room = s.notices.room;
  if (room && room->noticesPending()) {
    s.notices.closing.push_back(std::move(*room));
  }
  room.emplace(std::move(desc));
}

void closeRoom(CoopConnectionState& s, std::string reason) {
  if (s.notices.room) {
    s.notices.room->close(std::move(reason));
  }
}

void pollRoom(CoopConnectionState& s) {
  if (s.notices.room) {
    s.notices.room->poll();
  }
  for (net::RoomSession& closing : s.notices.closing) {
    closing.poll();
  }
  std::erase_if(s.notices.closing,
                [](const net::RoomSession& room) { return !room.noticesPending(); });
}

void settleConnection(CoopConnectionState& s, net::Millis now) {
  s.now = std::max(s.now, now);
  if (s.notices.room) {
    s.notices.room->poll(s.now);
  }
  pollRoom(s);
  std::erase_if(s.notices.leaving, [&](CoopLeavingLink& leaving) {
    leaving.peer->poll(s.now);
    return s.now >= leaving.until || leaving.peer->state() == net::PeerState::Failed;
  });
}

void closeConnection(CoopConnectionState& s) {
  closeRoom(s, {});
  if (s.link && s.view == CoopConnectionView::Connected &&
      s.link->phase() == game::coop::LinkPhase::Ready) {
    sayGoodbye(s, std::move(s.peer), std::move(s.link));
  }
  CoopHostSeating& seating = s.seating;
  for (CoopHostSeat& seat : seating.seats) {
    if (seat.link->phase() == game::coop::LinkPhase::Ready) {
      sayGoodbye(s, std::move(seat.peer), std::move(seat.link));
    }
  }
  seating.seats.clear();
  seating.open = false;
  seating.guestEverIn = false;
  seating.announced = {};
  seating.due = false;
  seating.playing = false;
  seating.openToNewPlayers = true;
  seating.departed.clear();
  s.player.returning = false;
  seating.code.clear();
  seating.token.clear();
  s.link.reset();
  ++s.generation;
  s.inPlay.clear();
  s.peer.reset();
  s.typed.clear();
  s.error.clear();
  s.view = CoopConnectionView::Closed;
}

game::coop::CoopLink* connectionLink(const CoopConnectionState& s) {
  if (!s.hosting) {
    return s.link.get();
  }
  const CoopHostSeat* seat = primarySeat(s);
  return seat != nullptr ? seat->link.get() : nullptr;
}

bool CoopConnection::host(bool listed) {
  CoopConnectionState& s = state_;
  if (!s.desc.configurationError.empty()) {
    return refuse(s, s.desc.configurationError);
  }
  if (!s.desc.host) {
    return refuse(s, "no_host_transport");
  }
  resetForHost(s);
  std::optional<net::PublicHost> listing;
  if (listed) {
    listing = net::PublicHost{.name = net::directoryName(s.player.name),
                              .icon = s.player.icon,
                              .compat = s.desc.compat,
                              .mode = "campaign"};
  }
  beginRoom(s, {.hosting = true,
                .listed = listed,
                .code = {},
                .server = s.desc.signalServer,
                .open = s.desc.open});
  auto peer = s.desc.host(listing);
  if (!peer) {
    refuse(s, "transport_unavailable");
    closeRoom(s, s.error);
    return false;
  }
  if (peer->state() == net::PeerState::Failed) {
    refuse(s, std::string{peerFailureName(peer->failure())});
    s.notices.room->observe(*peer);
    return false;
  }
  auto link = std::make_unique<game::coop::CoopLink>(
      game::coop::CoopLink::host(*peer, s.desc.identity, s.player.name, game::coop::LinkTimeouts{},
                                 game::coop::GuestPlayerId, s.desc.catalogHash));
  addHostSeat(s, {.peer = std::move(peer), .link = std::move(link), .generation = 0},
              hostSeatCount(s) > 2);
  s.view = View::Hosting;
  return true;
}

bool joinRoom(CoopConnectionState& s, std::string_view code) {
  const auto normalized = net::normalizedRoomCode(code);
  if (!normalized) {
    s.error = "bad_code";
    return false;
  }
  if (!s.desc.join) {
    return refuse(s, "no_join_transport");
  }
  if (!s.desc.configurationError.empty()) {
    return refuse(s, s.desc.configurationError);
  }
  s.hosting = false;
  s.seating.seats.clear();
  s.player.returning = false;
  beginRoom(s, {.hosting = false, .listed = false, .code = *normalized, .server = {}, .open = {}});
  s.peer = s.desc.join(*normalized);
  if (!s.peer) {
    refuse(s, "transport_unavailable");
    closeRoom(s, s.error);
    return false;
  }
  if (s.peer->state() == net::PeerState::Failed) {
    refuse(s, std::string{peerFailureName(s.peer->failure())});
    s.notices.room->observe(*s.peer);
    return false;
  }
  // Back to a room it was in: its seat key asks for its seat (#356).
  const auto& ticket = s.player.ticket;
  const std::uint64_t rejoinKey =
      ticket && ticket->code == *normalized ? ticket->key : std::uint64_t{0};
  s.player.returning = rejoinKey != 0;
  s.link = std::make_unique<game::coop::CoopLink>(
      game::coop::CoopLink::guest(*s.peer, s.desc.identity, s.player.name,
                                  game::coop::LinkTimeouts{}, rejoinKey, s.desc.catalogHash));
  ++s.generation;
  s.view = CoopConnectionView::Joining;
  return true;
}

void CoopCodeEntry::beginJoin() {
  closeRoom(*s_, {});
  s_->peer.reset();
  s_->link.reset();
  s_->seating.seats.clear();
  s_->hosting = false;
  s_->seating.open = false;
  ++s_->generation;
  s_->error.clear();
  s_->typed.clear();
  s_->view = CoopConnectionView::JoinEntry;
}

bool CoopCodeEntry::submitJoin() {
  return joinRoom(*s_, s_->typed);
}

void CoopCodeEntry::type(std::string_view text, bool enter) {
  if (s_->view != CoopConnectionView::JoinEntry)
    return;
  for (const char value : text) {
    if (lobbyCodeCharacter(value) && s_->typed.size() < net::RoomCodeLength) {
      s_->typed.push_back(value);
      s_->error.clear();
    }
  }
  if (enter)
    (void)joinRoom(*s_, s_->typed);
}

void failConnection(CoopConnectionState& s, std::string error) {
  s.error = std::move(error);
  s.view = CoopConnectionView::Error;
  closeRoom(s, s.error);
}

void CoopConnection::tick(net::Millis now) {
  settleConnection(state_, now);
  if (state_.view == View::Error)
    return;
  if (state_.hosting) {
    // Also with no link at all: a game under way waits for its next seat and its held ones (#356).
    tickHost(state_, now);
    return;
  }
  if (state_.link != nullptr) {
    tickGuest(state_, now);
  }
}

std::string connectionCode(const CoopConnectionState& s) {
  if (s.hosting) {
    if (!s.seating.code.empty()) {
      return s.seating.code;
    }
    return !s.seating.seats.empty() ? s.seating.seats.front().peer->roomCode() : std::string{};
  }
  if (s.peer != nullptr && !s.peer->roomCode().empty()) {
    return s.peer->roomCode();
  }
  // A guest's link has no code of its own: the room's is the one it joined.
  return s.notices.room && s.peer != nullptr ? s.notices.room->code() : std::string{};
}

void CoopLinkHandover::handLinkToPlay() {
  if (!s_->hosting) {
    if (s_->link != nullptr) {
      s_->inPlay.insert(s_->generation);
    }
    return;
  }
  for (const CoopGuestLink& guest : hostGuests(*s_)) {
    s_->inPlay.insert(guest.generation);
  }
}

bool CoopLinkHandover::linkInPlay() const {
  if (!s_->hosting) {
    return s_->link != nullptr && s_->inPlay.contains(s_->generation);
  }
  const auto in = hostGuests(*s_);
  return !in.empty() && s_->inPlay.contains(in.front().generation);
}

void CoopRoomPhase::markRoomReady(bool ready) {
  if (s_->notices.room) {
    s_->notices.room->markReady(ready);
  }
}

void CoopRoomPhase::markRoomPlaying() {
  if (s_->notices.room) {
    s_->notices.room->markPlaying();
  }
  if (s_->hosting) {
    markSeatsPlaying(*s_);
  }
}

bool CoopRoomPhase::settled() const {
  const CoopRoomNotices& notices = s_->notices;
  return notices.leaving.empty() && notices.closing.empty() &&
         (!notices.room || !notices.room->noticesPending());
}

std::string seatTicketText(const CoopSeatTicket& ticket) {
  return std::format("{}:{:x}", ticket.code, ticket.key);
}

std::optional<CoopSeatTicket> parseSeatTicket(std::string_view text) {
  const auto colon = text.rfind(':');
  if (colon == std::string_view::npos || colon == 0) {
    return std::nullopt;
  }
  const std::string_view hex = text.substr(colon + 1);
  std::uint64_t key = 0;
  const auto [end, error] = std::from_chars(hex.data(), hex.data() + hex.size(), key, 16);
  if (error != std::errc{} || end != hex.data() + hex.size() || key == 0) {
    return std::nullopt;
  }
  return CoopSeatTicket{.code = std::string{text.substr(0, colon)}, .key = key};
}

std::string_view coopConnectionViewName(CoopConnectionView view) {
  switch (view) {
  case CoopConnectionView::Closed:
    return "closed";
  case CoopConnectionView::Menu:
    return "menu";
  case CoopConnectionView::JoinEntry:
    return "join_entry";
  case CoopConnectionView::Hosting:
    return "hosting";
  case CoopConnectionView::Joining:
    return "joining";
  case CoopConnectionView::Connected:
    return "connected";
  case CoopConnectionView::Error:
    return "error";
  }
  return "error";
}

} // namespace dwe::app
