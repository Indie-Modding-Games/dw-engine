// The host's seats: one link per guest and one waiting for the next, the seats held for guests that
// dropped out of a game under way (#356), and what the server hears of them.
#include <dwe/core/log.hpp>

#include <algorithm>
#include <utility>

#include "coop/lobby/CoopConnectionState.hpp"

namespace dwe::app {
namespace {

std::uint64_t nextGeneration(CoopConnectionState& s) {
  return ++s.generation;
}

bool seatReady(const CoopHostSeat& seat) {
  return seat.link->phase() == game::coop::LinkPhase::Ready;
}

int readyGuests(const CoopConnectionState& s) {
  return static_cast<int>(std::ranges::count_if(s.seating.seats, seatReady));
}

// The lowest guest id no other seat holds (none when all are taken). `welcomed`: only the seats
// whose guest is in count (a waiting link's id is only what it would give).
std::optional<game::coop::PlayerId> freeGuestId(const CoopConnectionState& s,
                                                const CoopHostSeat* except, bool welcomed = false) {
  for (game::coop::PlayerId id = game::coop::GuestPlayerId;
       id < static_cast<game::coop::PlayerId>(hostSeatCount(s)); ++id) {
    const bool taken = std::ranges::any_of(s.seating.seats, [&](const CoopHostSeat& seat) {
      return &seat != except && seat.link->guestId() == id && (!welcomed || seatReady(seat));
    });
    // A guest that dropped out of the game keeps its seat for a while (#356).
    const bool held = std::ranges::any_of(
        s.seating.departed, [&](const CoopDeparted& departed) { return departed.id == id; });
    if (!taken && !held) {
      return id;
    }
  }
  return std::nullopt;
}

// The host's link still waiting for a guest, if any.
const CoopHostSeat* waitingSeat(const CoopConnectionState& s) {
  for (const CoopHostSeat& seat : s.seating.seats) {
    if (seat.link->phase() == game::coop::LinkPhase::Connecting && !seat.peer->peerFound() &&
        seat.peer->state() != net::PeerState::Failed) {
      return &seat;
    }
  }
  return nullptr;
}

std::uint64_t newSeatKey(CoopHostSeating& seating) {
  std::uint64_t key = 0;
  while (key == 0) {
    key = seating.random() ^ ++seating.keys;
  }
  return key;
}

// A guest coming back within the grace, by its seat key only: a name proves nothing (another
// player may have the same one), so a guest without its key joins as a new player.
std::optional<game::coop::Admission> admitDeparted(CoopHostSeating& seating,
                                                   std::uint64_t rejoinKey) {
  if (rejoinKey == 0) {
    return std::nullopt;
  }
  const auto back = std::ranges::find(seating.departed, rejoinKey, &CoopDeparted::key);
  if (back == seating.departed.end()) {
    return std::nullopt;
  }
  const game::coop::Admission admission{
      .refused = game::coop::RejectReason::None, .id = back->id, .seatKey = back->key};
  core::logInfo("coop: player {} came back to its seat", back->id);
  seating.departed.erase(back);
  return admission;
}

// Back before this host heard it drop (its old link has not timed out yet): the new link takes the
// seat over and the old one goes.
std::optional<game::coop::Admission>
admitTakeover(CoopHostSeating& seating, std::uint64_t rejoinKey, const CoopHostSeat& seat) {
  if (rejoinKey == 0) {
    return std::nullopt;
  }
  for (CoopHostSeat& other : seating.seats) {
    if (&other != &seat && seatReady(other) && other.link->seatKey() == rejoinKey) {
      core::logInfo("coop: player {} came back before its old link dropped", other.link->guestId());
      other.link->leave(game::coop::LeaveReason::SessionEnded);
      return game::coop::Admission{.refused = game::coop::RejectReason::None,
                                   .id = other.link->guestId(),
                                   .seatKey = rejoinKey};
    }
  }
  return std::nullopt;
}

// A guest's hello on one of the host's links: the seat it gets (#356).
game::coop::Admission admit(CoopConnectionState& s, const game::coop::Hello& hello,
                            const CoopHostSeat& seat) {
  using game::coop::RejectReason;
  CoopHostSeating& seating = s.seating;
  if (auto back = admitDeparted(seating, hello.rejoinKey)) {
    return *back;
  }
  if (auto back = admitTakeover(seating, hello.rejoinKey, seat)) {
    return *back;
  }
  if (seating.playing && !seating.openToNewPlayers) {
    return {.refused = RejectReason::Closed, .id = game::coop::GuestPlayerId, .seatKey = 0};
  }
  auto id = freeGuestId(s, &seat, true);
  if (!id && !seating.departed.empty()) {
    // A held seat never turns a player away (a restarted game has no key): the oldest one goes.
    const auto oldest = std::ranges::min_element(seating.departed, {}, &CoopDeparted::at);
    core::logInfo("coop: player {}'s held seat goes to the player joining now", oldest->id);
    id = oldest->id;
    seating.departed.erase(oldest);
  }
  if (!id) {
    return {.refused = RejectReason::RoomFull, .id = game::coop::GuestPlayerId, .seatKey = 0};
  }
  return {.refused = RejectReason::None, .id = *id, .seatKey = newSeatKey(seating)};
}

// Hands the host's link to admit().
void watchHello(CoopConnectionState& s, CoopHostSeat& seat) {
  // The seat may move in the seats; its link does not.
  const game::coop::CoopLink* link = seat.link.get();
  seat.link->admit([&s, link](const game::coop::Hello& hello) {
    for (const CoopHostSeat& candidate : s.seating.seats) {
      if (candidate.link.get() == link) {
        return admit(s, hello, candidate);
      }
    }
    return game::coop::Admission{.refused = game::coop::RejectReason::RoomFull,
                                 .id = game::coop::GuestPlayerId,
                                 .seatKey = 0};
  });
}

// Opens the next seat when the room takes more guests and none waits.
void openSeat(CoopConnectionState& s) {
  CoopHostSeating& seating = s.seating;
  if (!seating.open || hostSeatCount(s) <= 2 || waitingSeat(s) != nullptr || seating.code.empty() ||
      seating.token.empty() || static_cast<int>(seating.seats.size()) >= hostSeatCount(s) ||
      s.now < seating.retryAt) {
    return;
  }
  const int taken = readyGuests(s);
  auto peer = s.desc.seat(seating.code, seating.token, taken);
  if (!peer || peer->state() == net::PeerState::Failed) {
    // The server has no next seat for this room (gone, refused): the room keeps the guests it has.
    core::logWarning("coop: the room's next seat could not open; it takes no more guests");
    seating.open = false;
    return;
  }
  const game::coop::PlayerId id = freeGuestId(s, nullptr).value_or(game::coop::GuestPlayerId);
  auto link = std::make_unique<game::coop::CoopLink>(game::coop::CoopLink::host(
      *peer, s.desc.identity, s.player.name, game::coop::LinkTimeouts{}, id, s.desc.catalogHash));
  addHostSeat(s, {.peer = std::move(peer), .link = std::move(link), .generation = 0}, true);
  // The seat's address told the server how many guests are in; how the game goes follows.
  seating.announced = {.taken = taken, .playing = false, .joinable = true};
  seating.due = false;
}

// A seat held past the grace is free again.
void releaseExpiredHolds(CoopHostSeating& seating, net::Millis now) {
  std::erase_if(seating.departed, [&](const CoopDeparted& departed) {
    if (now - departed.at < CoopRejoinGrace) {
      return false;
    }
    core::logInfo("coop: player {} did not come back in time, its seat is free", departed.id);
    return true;
  });
}

void pollSeats(CoopConnectionState& s, net::Millis now) {
  CoopHostSeating& seating = s.seating;
  for (CoopHostSeat& seat : seating.seats) {
    if (seat.link->phase() == game::coop::LinkPhase::Connecting) {
      // The waiting link welcomes its guest with the lowest id free at that moment.
      if (const auto id = freeGuestId(s, &seat)) {
        seat.link->assignGuest(*id);
      }
    }
    seat.link->poll(now);
    if (seating.code.empty() && !seat.peer->roomCode().empty()) {
      seating.code = seat.peer->roomCode();
    }
    if (seating.token.empty() && !seat.peer->roomToken().empty()) {
      seating.token = seat.peer->roomToken();
    }
  }
}

bool seatEnded(const CoopHostSeat& seat) {
  const auto phase = seat.link->phase();
  return phase == game::coop::LinkPhase::Rejected || phase == game::coop::LinkPhase::Failed ||
         phase == game::coop::LinkPhase::Left;
}

// One guest's link ended in a room that stays open: its seat is held or retried, and it goes.
void dropSeat(CoopConnectionState& s, const CoopHostSeat& seat, net::Millis now) {
  CoopHostSeating& seating = s.seating;
  core::logInfo("coop: player {} {} the room", seat.link->guestId(),
                seat.link->remotePlayer() ? "left" : "did not get into");
  const game::coop::PlayerId id = seat.link->guestId();
  // A player that drops out of the game keeps its seat for a while (#356), unless it is back on
  // another link already (it took its seat over).
  const bool backAlready = std::ranges::any_of(seating.seats, [&](const CoopHostSeat& other) {
    return &other != &seat && seatReady(other) && other.link->guestId() == id;
  });
  if (seating.playing && seat.link->remotePlayer() && !backAlready) {
    seating.departed.push_back({.id = id, .key = seat.link->seatKey(), .at = now});
  }
  if (!seat.link->remotePlayer()) {
    // A waiting seat that ended without a guest (the server, the route): the next one opens in a
    // moment, not every frame.
    seating.retryAt = now + net::Millis{2000};
  }
  s.inPlay.erase(seat.generation);
  // The server counted its pair as a guest once both said done: it hears the real count again.
  seating.due = true;
  // What its link said last (a refusal's welcome, a goodbye) goes out before the link does.
  seat.peer->poll(now);
}

// Drops the links that ended; false when the room itself ended with them.
bool dropEndedSeats(CoopConnectionState& s, net::Millis now) {
  auto& seats = s.seating.seats;
  std::optional<std::string> lastReason;
  for (auto seat = seats.begin(); seat != seats.end();) {
    if (!seatEnded(*seat)) {
      ++seat;
      continue;
    }
    const bool lastLink = seats.size() == 1 && !s.seating.guestEverIn;
    if (hostSeatCount(s) <= 2 || lastLink) {
      // The room's only link ended (a two-seat room, or nobody ever came in): the room closes
      // with its reason, as it always did.
      failConnection(s, linkEndReason(seat->peer.get(), *seat->link));
      return false;
    }
    lastReason = linkEndReason(seat->peer.get(), *seat->link);
    dropSeat(s, *seat, now);
    seat = seats.erase(seat);
  }
  // A started game whose last guest went and that takes no one more ends its room as a two-seat
  // room did: no one is left to play with and no one can come in. A room that still seats players
  // waits for them (#356).
  if (lastReason && !s.seating.open && seats.empty()) {
    failConnection(s, *lastReason);
    return false;
  }
  return true;
}

// The server offers a seat that freed again (the waiting link says how many guests are in) and
// lists a game under way that takes players.
void announceSeats(CoopConnectionState& s) {
  CoopHostSeating& seating = s.seating;
  const net::SeatsNotice notice{
      .taken = readyGuests(s), .playing = seating.playing, .joinable = seating.openToNewPlayers};
  if (notice == seating.announced && !seating.due) {
    return;
  }
  if (const CoopHostSeat* waiting = waitingSeat(s)) {
    waiting->peer->announceSeats(notice);
    seating.announced = notice;
    seating.due = false;
  }
}

} // namespace

int hostSeatCount(const CoopConnectionState& s) {
  if (!s.desc.seat) {
    return 2;
  }
  return std::clamp(s.desc.seats, 2, static_cast<int>(game::coop::MaxPlayers));
}

std::vector<CoopGuestLink> hostGuests(const CoopConnectionState& s) {
  std::vector<CoopGuestLink> out;
  for (const CoopHostSeat& seat : s.seating.seats) {
    if (seatReady(seat)) {
      out.push_back(
          {.id = seat.link->guestId(), .link = seat.link.get(), .generation = seat.generation});
    }
  }
  std::ranges::sort(out, {}, &CoopGuestLink::id);
  return out;
}

std::vector<game::coop::PlayerId> hostArriving(const CoopConnectionState& s) {
  std::vector<game::coop::PlayerId> out;
  for (const CoopHostSeat& seat : s.seating.seats) {
    if (seat.link->phase() == game::coop::LinkPhase::Connecting && seat.peer->peerFound()) {
      out.push_back(seat.link->guestId());
    }
  }
  std::ranges::sort(out);
  return out;
}

std::vector<game::coop::PlayerId> hostHeld(const CoopConnectionState& s) {
  std::vector<game::coop::PlayerId> out;
  for (const CoopDeparted& departed : s.seating.departed) {
    out.push_back(departed.id);
  }
  std::ranges::sort(out);
  return out;
}

const CoopHostSeat* primarySeat(const CoopConnectionState& s) {
  const CoopHostSeat* first = nullptr;
  for (const CoopHostSeat& seat : s.seating.seats) {
    if (seatReady(seat) && (first == nullptr || seat.link->guestId() < first->link->guestId())) {
      first = &seat;
    }
  }
  if (first != nullptr) {
    return first;
  }
  if (const CoopHostSeat* waiting = waitingSeat(s); waiting != nullptr) {
    return waiting;
  }
  return s.seating.seats.empty() ? nullptr : &s.seating.seats.back();
}

void addHostSeat(CoopConnectionState& s, CoopHostSeat seat, bool watch) {
  s.seating.seats.push_back(std::move(seat));
  s.seating.seats.back().generation = nextGeneration(s);
  if (watch) {
    watchHello(s, s.seating.seats.back());
  }
}

void markSeatsPlaying(CoopConnectionState& s) {
  CoopHostSeating& seating = s.seating;
  seating.playing = true;
  if (hostSeatCount(s) > 2) {
    // A room of more seats goes on taking players (#356): the link waiting for the next one stays,
    // and the server hears the game is under way.
    return;
  }
  // A room of two: no more guests come in, and the link that waited for one goes.
  seating.open = false;
  std::erase_if(seating.seats, [](const CoopHostSeat& seat) {
    return seat.link->phase() == game::coop::LinkPhase::Connecting;
  });
}

void tickHost(CoopConnectionState& s, net::Millis now) {
  s.now = now;
  CoopHostSeating& seating = s.seating;
  releaseExpiredHolds(seating, now);
  pollSeats(s, now);
  // Until a guest is in, the room follows its first link (its code, its failure); a room of more
  // seats stays open once one was in, whoever leaves.
  if (s.notices.room && !seating.seats.empty() && (!seating.guestEverIn || hostSeatCount(s) <= 2)) {
    s.notices.room->observe(*seating.seats.front().peer);
  }
  if (!dropEndedSeats(s, now)) {
    return;
  }
  if (readyGuests(s) > 0) {
    seating.guestEverIn = true;
    s.view = CoopConnectionView::Connected;
  } else if (s.view == CoopConnectionView::Connected) {
    // Everyone left a room of more seats: the host waits for the next guest.
    s.view = CoopConnectionView::Hosting;
  }
  openSeat(s);
  announceSeats(s);
}

} // namespace dwe::app
