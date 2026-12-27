#pragma once

#include <CoopSpecies.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "coop/lobby/CoopLobbyState.hpp"

namespace dwe::app {

// The installed species in play, over the room's lobby and its game (CoopScreen::species).
class CoopLobbySpecies {
public:
  explicit CoopLobbySpecies(CoopLobbyState& state) : s_{&state} {}

  // This player's partner now.
  void bring(std::string_view species, bool again = false) { s_->species.bring(species, again); }
  // On the host: the wild ones of its map.
  void meetWild(std::string_view species) { s_->species.meetWild(species); }
  void receive(game::coop::PlayerId from, const game::coop::Message& message) {
    s_->species.receive(from, message);
  }
  // What the others must hear goes out over their links.
  void flush();
  [[nodiscard]] std::vector<game::coop::SpeciesNotice> takeNotices() {
    return s_->species.takeNotices();
  }
  [[nodiscard]] const game::coop::SpeciesDesk& desk() const { return s_->species; }
  // On the host: whether its start still has to say that some species in play is not alike for
  // everybody. It says so once for each such list; the next start plays.
  [[nodiscard]] bool startMustWarn() const;
  void warned() { s_->warnedOf = s_->species.gaps(); }
  // The start that comes plays with those species anyway.
  [[nodiscard]] bool startsAnyway() const;
  // The names of those species, once each.
  [[nodiscard]] std::string gapNames() const;

private:
  CoopLobbyState* s_;
};

} // namespace dwe::app
