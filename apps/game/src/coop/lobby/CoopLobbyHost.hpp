#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/coop/protocol.hpp>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/lobby/CoopLobbyState.hpp"

namespace dwe::app {

// The host's side of the lobby (CoopScreen::host): its guests, the saves they bring and the
// start that sends each the host's world.
class CoopLobbyHost {
public:
  explicit CoopLobbyHost(CoopLobbyState& state) : s_{&state} {}

  // The host's guests in the room, by id (none on a guest).
  [[nodiscard]] std::vector<CoopConnection::Guest> guests() const {
    return s_->connection.seating().guests();
  }
  // A guest's name (its online profile).
  [[nodiscard]] std::string guestName(game::coop::PlayerId id) const;
  // The species of a guest's partner, from the save it sent (empty until it arrives).
  [[nodiscard]] std::string_view partnerSpeciesOf(game::coop::PlayerId id) const {
    return guestPartnerSpecies(*s_, id);
  }
  [[nodiscard]] std::string saveModeOf(game::coop::PlayerId id) const;
  // Every guest in is ready (with its save), and there is at least one.
  [[nodiscard]] bool guestReady() const { return lobbyGuestsReady(*s_); }
  [[nodiscard]] bool takeStartRequested() { return std::exchange(s_->startRequested, false); }
  [[nodiscard]] bool selectingHostStart() const { return s_->selectingHostStart; }
  [[nodiscard]] core::Result<void> sendHostStart(std::string_view saveText);
  // A game in progress (#356): the guests in that picked their save while the game is under way
  // and still wait for the host's world, by id; `sendJoinInProgress` sends one of them the host's
  // world as it is now (its game's save of this moment), as the start sent it to the others. Only
  // a guest sent the world plays (guestStarted).
  [[nodiscard]] std::vector<game::coop::PlayerId> guestsWaitingForWorld() const;
  [[nodiscard]] core::Result<void> sendJoinInProgress(game::coop::PlayerId id,
                                                      std::string_view saveText);
  [[nodiscard]] bool guestStarted(game::coop::PlayerId id) const;
  // The guest joined (or came back to) the game once it was under way.
  [[nodiscard]] bool joinedLate(game::coop::PlayerId id) const;

private:
  CoopLobbyState* s_;
};

} // namespace dwe::app
