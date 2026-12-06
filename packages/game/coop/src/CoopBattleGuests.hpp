#pragma once

#include <CoopProtocol.hpp>

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace dwe::game::coop {

// The guests the host's battles see: who is there and the partner each one's newest offer puts
// up for them.
class BattleGuests {
public:
  // Guest `guest`'s newest offer of its partner for the host's battles.
  void receive(PlayerId guest, const BattleOffer& offer);
  // The partner of guest `guest`'s newest offer, free or not (a duel's fighter).
  [[nodiscard]] std::optional<BattleFighterProfile> lastProfile(PlayerId guest) const;
  // The partner `guest` offers now: none when it is not free to join or not there.
  [[nodiscard]] std::optional<BattleFighterProfile> offered(PlayerId guest) const;
  // Whether the partner of any of `guests` there dies or waits to be reborn (their offers say so).
  [[nodiscard]] bool partnerDying(std::span<const PlayerId> guests) const;
  // A guest's link is up: it sees the battles from now on.
  void guestJoined(PlayerId guest);
  [[nodiscard]] bool present(PlayerId guest) const;
  // The guests there, in id order.
  [[nodiscard]] std::vector<PlayerId> guests() const;

protected:
  // A guest dropped: it is no longer there and its offer goes.
  void dropGuest(PlayerId guest);

private:
  std::array<std::optional<BattleOffer>, MaxPlayers> offers_{};
  std::array<bool, MaxPlayers> present_{};
};

} // namespace dwe::game::coop
