// An engine addition: the original has no online play (docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/BattleOffers.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "coop/battles/BattleSpoils.hpp"
#include "coop/world/CoopWorld.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace coop = game::coop;

bool BattleOffers::here(coop::PlayerId player) const {
  return coopPlayerHere(play_->scene().field(), here_, player);
}

bool BattleOffers::partnersDying() const {
  std::vector<coop::PlayerId> here;
  for (const coop::PlayerId guest : referee_->guests()) {
    if (this->here(guest)) {
      here.push_back(guest);
    }
  }
  return play_->partnerDeathHoldsBattles() || referee_->partnerDying(here);
}

std::vector<BattleScreen::CoopAlly> BattleOffers::freeAllies(coop::PlayerId starter) const {
  std::vector<BattleScreen::CoopAlly> allies;
  if (std::ranges::contains(apart_, starter)) {
    return allies;
  }
  for (const coop::PlayerId guest : referee_->guests()) {
    const auto offered = referee_->offered(guest);
    if (guest != starter && offered && here(guest) && !std::ranges::contains(apart_, guest)) {
      allies.push_back({.owner = guest, .visitor = visitorOf(*offered)});
    }
  }
  return allies;
}

game::battle::CoopScaling
BattleOffers::scalingOf(coop::PlayerId starter,
                        std::span<const BattleScreen::CoopAlly> allies) const {
  std::int32_t helpers = 0;
  for (const coop::PlayerId guest : referee_->guests()) {
    if (guest != starter && !std::ranges::contains(allies, guest, &BattleScreen::CoopAlly::owner) &&
        here(guest)) {
      ++helpers;
    }
  }
  return {.level = sessionLevel_.value_or(play_->coopLevel()), .helpers = helpers};
}

void BattleOffers::seat(BattleScreen& screen, coop::PlayerId starter,
                        std::vector<BattleScreen::CoopAlly> allies) const {
  screen.coop().setCoopScaling(scalingOf(starter, allies));
  screen.coop().setCoopAllies(std::move(allies));
}

} // namespace dwe::app
