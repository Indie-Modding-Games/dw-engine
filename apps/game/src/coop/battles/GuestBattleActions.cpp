// An engine addition: the original has no online play (apps/docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/GuestBattleActions.hpp"

#include <dwe/core/log.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace coop = game::coop;

void GuestBattleActions::act(coop::BattleActionKind kind, const ui::UiValue& value) {
  std::int32_t number = 0;
  std::string item;
  if (const auto* given = std::get_if<double>(&value)) {
    number = static_cast<std::int32_t>(*given);
  } else if (const auto* text = std::get_if<std::string>(&value)) {
    item = *text;
  }
  if (kind == coop::BattleActionKind::ThrowItem) {
    // Paid from this player's bag once the host throws it (GuestBattles::followPurse); the target
    // is the fighter's number + 1, 0 for its own or the fighting one.
    if (!mayThrow(item)) {
      return;
    }
    followed_->purse.asked(followed_->mirror.frame()->frame);
    number = followed_->target.take();
  }
  if (auto action = followed_->mirror.action(kind, number, std::move(item))) {
    followed_->actions.push_back(std::move(*action));
  }
}

bool GuestBattleActions::mayThrow(const std::string& item) const {
  const auto& frame = followed_->mirror.frame();
  if (play_ != nullptr && frame && frame->bagAvailable && followed_->purse.canAsk() &&
      std::ranges::any_of(play_->coopThrowableItems(),
                          [&](const auto& stack) { return stack.first == item; })) {
    return true;
  }
  core::logInfo("coop: the throw of {} is refused here (bag {}, a throw awaits {})", item,
                frame && frame->bagAvailable ? "free" : "busy", !followed_->purse.canAsk());
  return false;
}

} // namespace dwe::app
