#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/net/room_session.hpp>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "coop/lobby/CoopLobbyState.hpp"

namespace dwe::app {

// The room as the lobby shows it (CoopScreen::lobby): who is in, how many it seats and how far
// it got.
class CoopLobbyRoom {
public:
  explicit CoopLobbyRoom(const CoopLobbyState& state) : s_{&state} {}

  // Everyone in the room, host first then by id, as the host knows it (on a guest, as the host's
  // lobby last said; before it, the host and this guest).
  [[nodiscard]] std::vector<CoopLobbyMember> members() const { return lobbyMembersOf(*s_); }
  // How many players the room seats, host included.
  [[nodiscard]] int capacity() const;
  [[nodiscard]] bool localReady() const { return s_->localReady; }
  [[nodiscard]] bool canStart() const { return lobbyGuestsReady(*s_); }
  [[nodiscard]] CoopConnection::View view() const { return s_->connection.view(); }
  [[nodiscard]] std::string code() const { return s_->connection.code(); }
  // Why the room failed or the last step was refused: an error code, or a message.
  [[nodiscard]] std::string error() const;
  // The room's phase (nullptr before the first room).
  [[nodiscard]] const net::RoomSession* session() const { return s_->connection.room(); }
  // On a guest: the host's lobby says its game is under way (a pick of the save joins it).
  [[nodiscard]] bool gameUnderway() const { return lobbyGameUnderway(*s_); }

private:
  const CoopLobbyState* s_;
};

// The host's room options (CoopScreen::options): whether its game under way takes new players,
// the co-op difficulty and roam, and how the next rooms connect.
class CoopRoomOptions {
public:
  explicit CoopRoomOptions(CoopLobbyState& state) : s_{&state} {}

  void setOpenToJoin(bool open);
  [[nodiscard]] std::optional<bool> takeOpenToJoinChange() {
    return std::exchange(s_->choices.openToJoinChange, std::nullopt);
  }
  // Whether the game under way takes new players (the host's choice, open by default).
  [[nodiscard]] bool openToNewPlayers() const { return lobbyOpenToNewPlayers(*s_); }
  void setCoopDifficulty(game::coop::CoopDifficulty difficulty) {
    s_->choices.difficulty = difficulty;
  }
  [[nodiscard]] std::optional<game::coop::CoopDifficulty> coopDifficulty() const;
  // The room's roam (#450): the host's own choice, which it changes only before its game starts;
  // on a guest, what the host's lobby says (none before it).
  void setCoopRoam(game::coop::CoopRoam roam);
  [[nodiscard]] std::optional<game::coop::CoopRoam> coopRoam() const;
  [[nodiscard]] std::optional<game::coop::CoopRoam> takeRoamChange() {
    return std::exchange(s_->choices.roamChange, std::nullopt);
  }
  // Connect the next rooms through a relay (TURN) only: the other player never learns this
  // machine's address (the online profile's «relay only»).
  void setRelayOnly(bool relayOnly) { s_->rtc->relayOnly = relayOnly; }

private:
  CoopLobbyState* s_;
};

} // namespace dwe::app
