#include <CoopBattleGuests.hpp>

#include <algorithm>

namespace dwe::game::coop {

std::optional<BattleFighterProfile> BattleGuests::lastProfile(PlayerId guest) const {
  if (!validGuest(guest) || !present_.at(guest) || !offers_.at(guest)) {
    return std::nullopt;
  }
  return offers_.at(guest)->fighter;
}

void BattleGuests::receive(PlayerId guest, const BattleOffer& offer) {
  if (validGuest(guest)) {
    offers_.at(guest) = offer;
  }
}

std::optional<BattleFighterProfile> BattleGuests::offered(PlayerId guest) const {
  if (!validGuest(guest) || !present_.at(guest)) {
    return std::nullopt;
  }
  const std::optional<BattleOffer>& offer = offers_.at(guest);
  if (!offer || !offer->available) {
    return std::nullopt;
  }
  return offer->fighter;
}

bool BattleGuests::partnerDying(std::span<const PlayerId> guests) const {
  return std::ranges::any_of(guests, [this](PlayerId guest) {
    return validGuest(guest) && present_.at(guest) && offers_.at(guest) &&
           offers_.at(guest)->partnerDying;
  });
}

void BattleGuests::guestJoined(PlayerId guest) {
  if (validGuest(guest)) {
    present_.at(guest) = true;
  }
}

void BattleGuests::dropGuest(PlayerId guest) {
  if (validGuest(guest)) {
    present_.at(guest) = false;
    offers_.at(guest).reset();
  }
}

bool BattleGuests::present(PlayerId guest) const {
  return validGuest(guest) && present_.at(guest);
}

std::vector<PlayerId> BattleGuests::guests() const {
  std::vector<PlayerId> there;
  for (PlayerId guest = GuestPlayerId; validPlayer(guest); ++guest) {
    if (present_.at(guest)) {
      there.push_back(guest);
    }
  }
  return there;
}

} // namespace dwe::game::coop
