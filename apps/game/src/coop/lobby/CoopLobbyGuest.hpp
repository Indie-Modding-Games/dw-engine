#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/save/slots.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "coop/lobby/CoopGuestReturn.hpp"
#include "coop/lobby/CoopLobbyState.hpp"

namespace dwe::app {

// A guest's side of the lobby (CoopScreen::guest): the save it brings, the host's world it gets
// back and the room it dropped out of.
class CoopLobbyGuest {
public:
  explicit CoopLobbyGuest(CoopLobbyState& state) : s_{&state} {}

  // On a guest, the species of the host's partner, from the save it sent (empty until it arrives);
  // on the host, its first guest's.
  [[nodiscard]] std::string_view remotePartnerSpecies() const;
  [[nodiscard]] bool startedInOtherVariant() const {
    return s_->guest.hostVariant != s_->guest.ownVariant;
  }
  [[nodiscard]] const std::string& hostVariant() const { return s_->guest.hostVariant; }
  [[nodiscard]] const std::string& ownVariant() const { return s_->guest.ownVariant; }
  [[nodiscard]] bool takeGuestProfileRequest() {
    return std::exchange(s_->guestProfileRequest, false);
  }
  [[nodiscard]] bool selectingGuestProfile() const { return s_->selectingGuestProfile; }
  [[nodiscard]] std::optional<std::string> takeRemoteStartText() {
    return std::exchange(s_->guest.remoteStartText, std::nullopt);
  }
  [[nodiscard]] core::Result<void> provideGuestSave(std::string_view saveText,
                                                    game::save::SlotId slot, bool backup);
  [[nodiscard]] std::optional<CoopGuestHome::Home> broughtHome() const;
  void keepBrought(std::string text);
  // On a guest that dropped out of a game under way: the room's code, to go back to it (it keeps
  // its seat for a while, CoopRejoinGrace); empty when the host ended the game itself.
  [[nodiscard]] std::string droppedFrom() const;

private:
  CoopLobbyState* s_;
};

} // namespace dwe::app
