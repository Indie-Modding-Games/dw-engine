// The item trades between players of a co-op game (#360; apps/docs/architecture/multiplayer.md,
// "Item trades"): an engine addition, the original has no online play.
#include "coop/trades/CoopTrades.hpp"

#include <CoreLog.hpp>
#include <FieldParts.hpp>
#include <InputState.hpp>

#include <cmath>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "coop/trades/CoopTradeSteps.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

namespace coop = game::coop;

using trade_steps::deliver;
using trade_steps::flush;
using trade_steps::fromParty;
using trade_steps::hideDocument;
using trade_steps::publish;
using trade_steps::receive;

namespace {

// The text key of a closed trade's notice: the player it names is `by`, or this player itself.
std::string noticeKey(coop::TradeOutcome outcome, bool self) {
  switch (outcome) {
  case coop::TradeOutcome::Done:
    return "coop_trade.notice.done";
  case coop::TradeOutcome::Refused:
    return "coop_trade.notice.refused";
  case coop::TradeOutcome::Cancelled:
    return self ? "coop_trade.notice.cancelled_self" : "coop_trade.notice.cancelled";
  case coop::TradeOutcome::Left:
    return "coop_trade.notice.left";
  case coop::TradeOutcome::Busy:
    return self ? "coop_trade.notice.busy_self" : "coop_trade.notice.busy";
  case coop::TradeOutcome::Apart:
    return "coop_trade.notice.apart";
  case coop::TradeOutcome::Missing:
    return self ? "coop_trade.notice.missing_self" : "coop_trade.notice.missing";
  case coop::TradeOutcome::Untradeable:
    return self ? "coop_trade.notice.untradeable_self" : "coop_trade.notice.untradeable";
  case coop::TradeOutcome::NoRoom:
    return self ? "coop_trade.notice.no_room_self" : "coop_trade.notice.no_room";
  }
  return "coop_trade.notice.cancelled";
}

void tradeNoticeOf(CoopTradeState& s, const coop::TradeClosed& closed) {
  const bool self = s.party && closed.by == s.party->self();
  core::logInfo("coop: trade {} closed: {} (player {})", closed.trade,
                noticeKey(closed.outcome, self), closed.by);
  // A notice names the other player of the trade; its text says when it is about this one.
  s.notice = CoopTradeNotice{.key = noticeKey(closed.outcome, self),
                             .player = self || closed.outcome == coop::TradeOutcome::Done
                                           ? s.lastOther.value_or(closed.by)
                                           : closed.by};
}

std::optional<coop::PlayerId> nearestTrade(const CoopTradeState& s, const PlaySession& play) {
  const FieldFeature& scene = play.scene();
  const auto own = scene.field().actors().host().state();
  const CoopViews& views = scene.parts().coop.coopViews;
  std::optional<coop::PlayerId> best;
  float bestDistance = CoopTradeReach;
  for (const game::field::PlayerId id : views.coopPlayers()) {
    if (s.party && id == s.party->self()) {
      continue;
    }
    const auto pose = views.coopDrawnPose(id);
    if (!pose) {
      continue;
    }
    const float distance =
        std::hypot(pose->position.x - own.position.x, pose->position.z - own.position.z);
    if (distance <= bestDistance) {
      bestDistance = distance;
      best = id;
    }
  }
  return best;
}

} // namespace

void CoopTrades::tick(PlaySession& play, std::span<const CoopBridgePeer> links, Role role,
                      coop::PlayerId self, std::span<const coop::TradePlace> world,
                      const LabelOf& labelOf) {
  CoopTradeState& s = state_;
  if (role == Role::None || links.empty()) {
    if (s.role != Role::None) {
      reset();
    }
    return;
  }
  s.role = role;
  s.world.assign(world.begin(), world.end());
  if (!s.party || s.party->self() != self) {
    s.party.emplace(self);
  }
  s.bag.attach(play.coopInventory());
  receive(s, links);
  // A battle of this player's own (a guest's solo one, or one it watches) calls its trade off.
  const bool battling = play.battleScreen().active() || play.heldForCoopBattle();
  if (battling && s.party->state() && s.party->state()->phase != coop::TradePhase::Executing) {
    fromParty(s, s.party->cancel());
  }
  if (s.role == Role::Host) {
    deliver(s, s.broker.tick(s.world));
  }
  flush(s, links);
  if (auto closed = s.party->takeClosed()) {
    tradeNoticeOf(s, *closed);
  }
  publish(s, play, labelOf);
}

void CoopTrades::press(const input::InputState& input, const PlaySession& play) {
  const CoopTradeState& s = state_;
  if (!s.party || s.role == Role::None || !input.wasPressed(CoopTradeAction) ||
      !play.fieldRunning()) {
    return;
  }
  if (s.party->state() || s.party->asking()) {
    return;
  }
  // Who is near is read where the frame draws the players (askNearest), as the tag's hint is.
  state_.askPressed = true;
}

bool CoopTrades::askNearest(const PlaySession& play, coop::PlayerId tagged) {
  CoopTradeState& s = state_;
  const bool free = s.party && !s.party->state() && !s.party->asking() && play.fieldRunning();
  const auto with = free ? nearestTrade(s, play) : std::nullopt;
  if (std::exchange(s.askPressed, false) && free) {
    if (with) {
      fromParty(s, s.party->ask(*with));
      return false;
    }
    s.notice = Notice{.key = "coop_trade.notice.no_one_near", .player = s.party->self()};
  }
  return with == tagged;
}

void CoopTrades::playerLeft(coop::PlayerId player) {
  CoopTradeState& s = state_;
  if (s.role != Role::Host) {
    return;
  }
  std::erase_if(s.world, [&](const coop::TradePlace& place) { return place.player == player; });
  deliver(s, s.broker.leave(player));
  std::erase_if(s.outbox, [&](const coop::TradeMail& mail) { return mail.to == player; });
  if (!s.party) {
    return;
  }
  if (auto closed = s.party->takeClosed()) {
    tradeNoticeOf(s, *closed);
  }
}

void CoopTrades::hostLeft() {
  CoopTradeState& s = state_;
  if (s.party) {
    s.party->hostLeft();
    static_cast<void>(s.party->takeClosed());
  }
  s.ownOut.clear();
  hideDocument(s);
}

void CoopTrades::reset() {
  CoopTradeState& s = state_;
  s.role = Role::None;
  s.broker = {};
  s.world.clear();
  s.party.reset();
  s.bag.attach(nullptr);
  s.outbox.clear();
  s.ownOut.clear();
  s.invitedNotice.reset();
  s.askPressed = false;
  hideDocument(s);
}

std::optional<CoopTrades::Notice> CoopTrades::takeNotice() {
  return std::exchange(state_.notice, std::nullopt);
}

const std::optional<coop::TradeParty>& CoopTrades::party() const {
  return state_.party;
}

} // namespace dwe::app
