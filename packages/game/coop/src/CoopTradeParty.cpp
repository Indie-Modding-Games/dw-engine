#include <CoopTrade.hpp>
#include <CoopTradeParty.hpp>

#include <utility>

namespace dwe::game::coop {

std::optional<Message> TradeTable::answer(bool accept) {
  if (!state_ || state_->phase != TradePhase::Asked || side() != 1U) {
    return std::nullopt;
  }
  return TradeAnswer{.trade = state_->trade, .accept = accept};
}

std::optional<Message> TradeTable::offer(std::vector<TradeItem> items) {
  const auto own = side();
  if (!state_ || !own || state_->phase != TradePhase::Open || !validOffer(items) ||
      items == draft_) {
    return std::nullopt;
  }
  draft_ = items;
  // As the host will: the table changed, so neither confirmation stands.
  state_->offers[*own] = items;
  state_->confirmed = {false, false};
  offerInFlight_ = true;
  return TradeOffer{.trade = state_->trade, .items = std::move(items)};
}

bool TradeTable::canConfirm() const {
  return state_ && side() && state_->phase == TradePhase::Open && !offerInFlight_ &&
         !(state_->offers[0].empty() && state_->offers[1].empty());
}

std::optional<Message> TradeTable::confirm(bool confirmed) {
  const auto own = side();
  if (!canConfirm() || state_->confirmed[*own] == confirmed) {
    return std::nullopt;
  }
  state_->confirmed[*own] = confirmed;
  return TradeConfirm{.trade = state_->trade, .revision = state_->revision, .confirmed = confirmed};
}

std::optional<std::size_t> TradeTable::side() const {
  if (!state_) {
    return std::nullopt;
  }
  if (state_->players[0] == self_) {
    return 0U;
  }
  if (state_->players[1] == self_) {
    return 1U;
  }
  return std::nullopt;
}

bool TradeTable::hear(const TradeState& update) {
  const std::size_t own = update.players[0] == self_ ? 0U : 1U;
  if (update.players[own] != self_ || (state_ && state_->trade != update.trade)) {
    return false;
  }
  // The host's table, except this player's own offer while its last change is on the way.
  const bool echoed = !offerInFlight_ || update.offers[own] == draft_;
  std::vector<TradeItem> keep = draft_;
  state_ = update;
  if (echoed) {
    offerInFlight_ = false;
    draft_ = update.offers[own];
  } else {
    state_->offers[own] = std::move(keep);
    state_->confirmed = {false, false};
  }
  return true;
}

void TradeTable::clearTable() {
  state_.reset();
  draft_.clear();
  offerInFlight_ = false;
}

std::optional<Message> TradeParty::ask(PlayerId with) {
  if (state() || ask_.whom() || with == self() || !validPlayer(with)) {
    return std::nullopt;
  }
  ask_.start(with);
  return TradeAsk{.with = with};
}

std::optional<Message> TradeParty::cancel() {
  if (state() && state()->phase != TradePhase::Executing) {
    return TradeCancel{.trade = state()->trade};
  }
  if (!state() && ask_.whom()) {
    // The host has not numbered the ask yet: it is called off as soon as it does.
    ask_.callOff();
  }
  return std::nullopt;
}

std::vector<Message> TradeParty::receive(const Message& message, TradeBag& bag) {
  std::vector<Message> replies;
  if (const auto* update = std::get_if<TradeState>(&message)) {
    hearState(*update, replies);
  } else if (const auto* prepare = std::get_if<TradePrepare>(&message)) {
    if (state() && state()->trade == prepare->trade) {
      prepared_ = *prepare;
      replies.emplace_back(TradeReply{.trade = prepare->trade,
                                      .step = TradeStep::Prepared,
                                      .check = bag.check(prepare->give, prepare->get)});
    }
  } else if (const auto* commit = std::get_if<TradeCommit>(&message)) {
    replies.emplace_back(apply(*commit, bag));
  } else if (const auto* revert = std::get_if<TradeRevert>(&message)) {
    if (applied_ == revert->trade) {
      bag.undo();
      applied_.reset();
    }
  } else if (const auto* closed = std::get_if<TradeClosed>(&message)) {
    const bool ours = state() ? state()->trade == closed->trade : ask_.whom().has_value();
    if (ours) {
      closed_ = *closed;
      close();
    }
  }
  return replies;
}

void TradeParty::hearState(const TradeState& update, std::vector<Message>& replies) {
  if (!hear(update)) {
    return;
  }
  if (ask_.whom() && side() == 0U) {
    ask_.taken();
  }
  if (update.phase != TradePhase::Executing && ask_.takeCancel()) {
    replies.emplace_back(TradeCancel{.trade = update.trade});
  }
}

TradeReply TradeParty::apply(const TradeCommit& commit, TradeBag& bag) {
  TradeCheck check = TradeCheck::Ok;
  if (applied_ == commit.trade) {
    return TradeReply{.trade = commit.trade, .step = TradeStep::Applied, .check = check};
  }
  if (!prepared_ || prepared_->trade != commit.trade) {
    // Nothing to apply: this side never checked that swap.
    check = TradeCheck::Missing;
  } else {
    check = bag.apply(prepared_->give, prepared_->get);
    if (check == TradeCheck::Ok) {
      applied_ = commit.trade;
    }
  }
  return TradeReply{.trade = commit.trade, .step = TradeStep::Applied, .check = check};
}

void TradeParty::hostLeft() {
  if (state() || ask_.whom()) {
    closed_ = TradeClosed{
        .trade = state() ? state()->trade : 0U, .outcome = TradeOutcome::Left, .by = HostPlayerId};
  }
  close();
}

void TradeParty::close() {
  clearTable();
  ask_.clear();
  prepared_.reset();
  applied_.reset();
}

std::optional<TradeClosed> TradeParty::takeClosed() {
  return std::exchange(closed_, std::nullopt);
}

} // namespace dwe::game::coop
