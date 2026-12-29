#pragma once

#include <CoopLink.hpp>
#include <NetSignal.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/lobby/CoopConnectionState.hpp"

namespace dwe::app {

// The room code a guest types to join (CoopConnection::entry).
class CoopCodeEntry {
public:
  explicit CoopCodeEntry(CoopConnectionState& state) : s_{&state} {}

  void beginJoin();
  bool submitJoin();
  void type(std::string_view text, bool enter);
  [[nodiscard]] const std::string& typed() const { return s_->typed; }
  [[nodiscard]] bool takesText() const { return s_->view == CoopConnectionView::JoinEntry; }

private:
  CoopConnectionState* s_;
};

// Who is in the room (CoopConnection::seating).
class CoopSeating {
public:
  explicit CoopSeating(const CoopConnectionState& state) : s_{&state} {}

  // On the host: its guests in, by id (the waiting link and guests still saying hello are not).
  [[nodiscard]] std::vector<CoopGuestLink> guests() const { return hostGuests(*s_); }
  // On the host: the ids of guests on their way in (their link found the room, no hello yet).
  [[nodiscard]] std::vector<game::coop::PlayerId> arriving() const { return hostArriving(*s_); }
  // How many players this room seats, host included (2 for a guest until the host's lobby says).
  [[nodiscard]] int seats() const { return s_->hosting ? hostSeatCount(*s_) : 2; }
  // On the host: the guests that dropped out of the game and keep their seat for now, by id.
  [[nodiscard]] std::vector<game::coop::PlayerId> held() const { return hostHeld(*s_); }
  // On the host: the game is under way (CoopRoomPhase::markRoomPlaying).
  [[nodiscard]] bool playing() const { return s_->seating.playing; }
  // On the host: whether a game under way takes new players (open, the default) or only the
  // guests coming back to their seat. The room's listing shows it.
  [[nodiscard]] bool openToNewPlayers() const { return s_->seating.openToNewPlayers; }
  // On a guest: this link came back to the seat it had in this room (its seat key went in the
  // hello). The host decides: the welcome's id says whether it got the same seat.
  [[nodiscard]] bool returning() const { return s_->player.returning; }
  [[nodiscard]] const std::string& playerName() const { return s_->player.name; }
  // The other player's name once it is in (the first guest's on the host, the host's on the
  // guest); empty otherwise.
  [[nodiscard]] std::string remoteName() const {
    const game::coop::CoopLink* other = connectionLink(*s_);
    return other != nullptr ? other->remoteName() : std::string{};
  }

private:
  const CoopConnectionState* s_;
};

// Each link has one inbox. Once the play session's gameplay bridge reads it, the lobby must not:
// draining it too starved the bridge of snapshots and guest commands, so remote players drew as
// bare shadows. A new link (another room, another guest) goes back to the lobby on its own
// (CoopConnection::handover).
class CoopLinkHandover {
public:
  explicit CoopLinkHandover(CoopConnectionState& state) : s_{&state} {}

  // Changes whenever the link is replaced or dropped, so whoever kept a pointer to the old one can
  // tell it is gone (a freed link's address may be reused by the next one).
  [[nodiscard]] std::uint64_t linkGeneration() const { return s_->generation; }
  // Handing over hands every link in now (the guest's, or each of the host's guests).
  void handLinkToPlay();
  void takeLinkBack() { s_->inPlay.clear(); }
  // One link only: a guest's link that play reads from now on, or gives back (that guest left
  // the game while the others play on).
  void handLinkToPlay(std::uint64_t generation) { s_->inPlay.insert(generation); }
  void takeLinkBack(std::uint64_t generation) { s_->inPlay.erase(generation); }
  // The guest's link, or the host's first guest's.
  [[nodiscard]] bool linkInPlay() const;
  // Whether the play session reads the link of generation `generation`.
  [[nodiscard]] bool linkInPlay(std::uint64_t generation) const {
    return s_->inPlay.contains(generation);
  }

private:
  CoopConnectionState* s_;
};

// How far the room got, and its notices to the server (CoopConnection::phase).
class CoopRoomPhase {
public:
  explicit CoopRoomPhase(CoopConnectionState& state) : s_{&state} {}

  // Everyone picked what they play (or one took it back), and the game started. A room of two
  // takes no more guests from then on; a room of more seats keeps one waiting (#356).
  void markRoomReady(bool ready);
  void markRoomPlaying();
  // On the host: whether a game under way takes new players (CoopSeating::openToNewPlayers).
  void setOpenToNewPlayers(bool open) { s_->seating.openToNewPlayers = open; }
  // Moves the room's notices on, also once the lobby closed (CoopConnection::tick does it as
  // well).
  void pollRoom() { dwe::app::pollRoom(*s_); }
  // pollRoom(), plus flushing the goodbyes of links that left.
  void settle(net::Millis now) { settleConnection(*s_, now); }
  // Nothing of a closed room is still on its way: its goodbyes and its notices to the directory.
  [[nodiscard]] bool settled() const;

private:
  CoopConnectionState* s_;
};

// This player as the rooms know it (CoopConnection::player).
class CoopPlayerCard {
public:
  explicit CoopPlayerCard(CoopConnectionState& state) : s_{&state} {}

  // This player's name (its online profile): the guest gives it to the host when it joins, the
  // host to the guest when it lets it in, and a public room is listed with it.
  void setPlayerName(std::string name) { s_->player.name = std::move(name); }
  // The profile icon a public room is listed with.
  void setPlayerIcon(std::string icon) { s_->player.icon = std::move(icon); }
  // The directory's compatibility key of these rooms.
  [[nodiscard]] const std::string& compat() const { return identified(s_->desc).compat; }
  // The installed species, for the one who keeps them (CoopLobbyState::species).
  [[nodiscard]] net::ContentPrints takeSpecies() { return std::exchange(s_->desc.species, {}); }
  [[nodiscard]] const std::optional<CoopSeatTicket>& seatTicket() const {
    return s_->player.ticket;
  }
  void restoreSeatTicket(CoopSeatTicket ticket) { s_->player.ticket = std::move(ticket); }

private:
  CoopConnectionState* s_;
};

} // namespace dwe::app
