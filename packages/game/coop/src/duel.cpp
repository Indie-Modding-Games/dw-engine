#include <dwe/game/coop/duel.hpp>

#include <algorithm>
#include <type_traits>
#include <utility>
#include <variant>

namespace dwe::game::coop {

namespace {

const DuelPlace* placeOf(DuelWorld world, PlayerId player) {
  const auto found = std::ranges::find(world, player, &DuelPlace::player);
  return found == world.end() ? nullptr : &*found;
}

std::optional<DuelOutcome> outcomeOf(DuelBlock block) {
  switch (block) {
  case DuelBlock::None:
    return std::nullopt;
  case DuelBlock::Battling:
    return DuelOutcome::Battling;
  case DuelBlock::Busy:
    return DuelOutcome::Busy;
  case DuelBlock::Asleep:
    return DuelOutcome::Asleep;
  case DuelBlock::Reborn:
    return DuelOutcome::Reborn;
  }
  return DuelOutcome::Busy;
}

bool inDuel(const DuelState& state, PlayerId player) {
  return state.players[0] == player || state.players[1] == player;
}

} // namespace

std::optional<DuelBlocked> duelBlocked(DuelWorld world, std::string_view arena,
                                       std::array<PlayerId, 2> players) {
  for (const PlayerId player : players) {
    const DuelPlace* place = placeOf(world, player);
    if (place == nullptr) {
      return DuelBlocked{.outcome = DuelOutcome::Left, .by = player};
    }
    if (arena.empty() || place->map != arena) {
      return DuelBlocked{.outcome = DuelOutcome::Apart, .by = player};
    }
  }
  for (const PlayerId player : players) {
    if (const auto outcome = outcomeOf(placeOf(world, player)->block)) {
      return DuelBlocked{.outcome = *outcome, .by = player};
    }
  }
  return std::nullopt;
}

// ---- The host's broker ----

std::vector<DuelMail> DuelBroker::receive(PlayerId from, const Message& message, DuelWorld world,
                                          std::string_view arena, std::uint64_t now) {
  std::vector<DuelMail> out;
  if (const auto* asked = std::get_if<DuelAsk>(&message)) {
    ask(from, *asked, world, arena, now, out);
    return out;
  }
  Challenge* challenge = challengeOf(from);
  if (challenge == nullptr) {
    return out;
  }
  DuelState& state = challenge->state;
  if (const auto* answered = std::get_if<DuelAnswer>(&message)) {
    if (answered->duel != state.duel || state.phase != DuelPhase::Asked ||
        state.players[1] != from) {
      return out;
    }
    if (!answered->accept) {
      close(state.duel, answered->reason, from, out);
    } else if (fighting()) {
      close(state.duel, DuelOutcome::Battling, from, out);
    } else if (const auto blocked = duelBlocked(world, arena, state.players)) {
      close(state.duel, blocked->outcome, blocked->by, out);
    } else {
      state.phase = DuelPhase::Fighting;
      state.secondsLeft = 0;
      start_ = state;
      broadcast(state, out);
    }
  } else if (const auto* cancelled = std::get_if<DuelCancel>(&message)) {
    if (cancelled->duel == state.duel && state.phase == DuelPhase::Asked &&
        state.players[0] == from) {
      close(state.duel, DuelOutcome::Cancelled, from, out);
    }
  }
  return out;
}

void DuelBroker::ask(PlayerId from, const DuelAsk& ask, DuelWorld world, std::string_view arena,
                     std::uint64_t now, std::vector<DuelMail>& out) {
  if (ask.with == from || !validPlayer(ask.with) || challengeOf(from) != nullptr) {
    return;
  }
  const std::uint32_t duel = next_++;
  Challenge challenge{.state = {.duel = duel,
                                .players = {from, ask.with},
                                .phase = DuelPhase::Asked,
                                .secondsLeft = DuelAskSeconds},
                      .since = now};
  const DuelClosed refused{
      .duel = duel, .outcome = DuelOutcome::Busy, .by = ask.with, .players = {from, ask.with}};
  if (challengeOf(ask.with) != nullptr) {
    out.push_back({.to = from, .message = refused});
    return;
  }
  if (const auto blocked = duelBlocked(world, arena, challenge.state.players)) {
    DuelClosed closed = refused;
    closed.outcome = blocked->outcome;
    closed.by = blocked->by;
    out.push_back({.to = from, .message = closed});
    return;
  }
  duels_.emplace(duel, challenge);
  broadcast(challenge.state, out);
}

std::vector<DuelMail> DuelBroker::tick(DuelWorld world, std::string_view arena, std::uint64_t now) {
  std::vector<DuelMail> out;
  std::vector<std::pair<std::uint32_t, DuelBlocked>> closing;
  for (const auto& [duel, challenge] : duels_) {
    const DuelState& state = challenge.state;
    for (const PlayerId player : state.players) {
      const DuelPlace* place = placeOf(world, player);
      if (place == nullptr) {
        closing.emplace_back(duel, DuelBlocked{.outcome = DuelOutcome::Left, .by = player});
        break;
      }
      // An empty map is a map change: the host's own leaves the arena with it.
      if (place->map.empty() || arena.empty() || place->map != arena) {
        closing.emplace_back(duel, DuelBlocked{.outcome = state.phase == DuelPhase::Fighting
                                                              ? DuelOutcome::Left
                                                              : DuelOutcome::Apart,
                                               .by = player});
        break;
      }
      if (state.phase == DuelPhase::Asked && place->block == DuelBlock::Battling) {
        closing.emplace_back(duel, DuelBlocked{.outcome = DuelOutcome::Battling, .by = player});
        break;
      }
    }
    if (state.phase == DuelPhase::Asked &&
        std::ranges::none_of(closing, [&](const auto& each) { return each.first == duel; }) &&
        now >= challenge.since + DuelAskTicks) {
      closing.emplace_back(duel,
                           DuelBlocked{.outcome = DuelOutcome::Expired, .by = state.players[1]});
    }
  }
  for (const auto& [duel, why] : closing) {
    if (why.outcome == DuelOutcome::Left && duels_.at(duel).state.phase == DuelPhase::Fighting) {
      forfeit_ = why.by;
    }
    close(duel, why.outcome, why.by, out);
  }
  return out;
}

std::vector<DuelMail> DuelBroker::leave(PlayerId player) {
  std::vector<DuelMail> out;
  if (const Challenge* challenge = challengeOf(player)) {
    if (challenge->state.phase == DuelPhase::Fighting) {
      forfeit_ = player;
    }
    close(challenge->state.duel, DuelOutcome::Left, player, out, player);
  }
  return out;
}

std::optional<DuelState> DuelBroker::takeStart() {
  return std::exchange(start_, std::nullopt);
}

std::optional<PlayerId> DuelBroker::takeForfeit() {
  return std::exchange(forfeit_, std::nullopt);
}

std::vector<DuelMail> DuelBroker::failed(std::uint32_t duel) {
  std::vector<DuelMail> out;
  if (const auto found = duels_.find(duel); found != duels_.end()) {
    close(duel, DuelOutcome::Failed, found->second.state.players[0], out);
  }
  return out;
}

std::vector<DuelMail> DuelBroker::finished(std::uint32_t duel, std::optional<PlayerId> winner) {
  std::vector<DuelMail> out;
  const auto found = duels_.find(duel);
  if (found == duels_.end() || found->second.state.phase != DuelPhase::Fighting) {
    return out;
  }
  if (winner && inDuel(found->second.state, *winner)) {
    close(duel, DuelOutcome::Won, *winner, out);
  } else {
    close(duel, DuelOutcome::Draw, found->second.state.players[0], out);
  }
  return out;
}

std::optional<DuelState> DuelBroker::duelOf(PlayerId player) const {
  for (const auto& [duel, challenge] : duels_) {
    if (inDuel(challenge.state, player)) {
      return challenge.state;
    }
  }
  return std::nullopt;
}

std::optional<DuelState> DuelBroker::fighting() const {
  for (const auto& [duel, challenge] : duels_) {
    if (challenge.state.phase == DuelPhase::Fighting) {
      return challenge.state;
    }
  }
  return std::nullopt;
}

DuelBroker::Challenge* DuelBroker::challengeOf(PlayerId player) {
  for (auto& [duel, challenge] : duels_) {
    if (inDuel(challenge.state, player)) {
      return &challenge;
    }
  }
  return nullptr;
}

void DuelBroker::broadcast(const DuelState& state, std::vector<DuelMail>& out) const {
  for (const PlayerId player : state.players) {
    out.push_back({.to = player, .message = state});
  }
}

void DuelBroker::close(std::uint32_t duel, DuelOutcome outcome, PlayerId by,
                       std::vector<DuelMail>& out, std::optional<PlayerId> gone) {
  const auto found = duels_.find(duel);
  if (found == duels_.end()) {
    return;
  }
  const DuelState state = found->second.state;
  duels_.erase(found);
  if (start_ && start_->duel == duel) {
    start_.reset();
  }
  const DuelClosed closed{.duel = duel, .outcome = outcome, .by = by, .players = state.players};
  for (const PlayerId player : state.players) {
    if (player != gone) {
      out.push_back({.to = player, .message = closed});
    }
  }
}

// ---- A player's side ----

std::optional<Message> DuelParty::ask(PlayerId with) {
  if (with == self_ || state_ || asking_) {
    return std::nullopt;
  }
  asking_ = with;
  cancelAsked_ = false;
  return DuelAsk{.with = with};
}

std::optional<Message> DuelParty::answer(bool accept, DuelOutcome reason) {
  if (!invited() || answered_) {
    return std::nullopt;
  }
  answered_ = true;
  return DuelAnswer{.duel = state_->duel, .accept = accept, .reason = reason};
}

std::optional<Message> DuelParty::cancel() {
  if (state_ && state_->phase == DuelPhase::Asked && side() == 0U) {
    return DuelCancel{.duel = state_->duel};
  }
  if (asking_ && !state_) {
    cancelAsked_ = true;
  }
  return std::nullopt;
}

void DuelParty::receive(const Message& message) {
  if (const auto* state = std::get_if<DuelState>(&message)) {
    if (!inDuel(*state, self_)) {
      return;
    }
    if (!state_ || state_->duel != state->duel) {
      answered_ = false;
    }
    state_ = *state;
    asking_.reset();
    // A challenge called off before the host took it.
    if (std::exchange(cancelAsked_, false) && state->phase == DuelPhase::Asked &&
        state->players[0] == self_) {
      closed_ = DuelClosed{.duel = state->duel,
                           .outcome = DuelOutcome::Cancelled,
                           .by = self_,
                           .players = state->players};
    }
  } else if (const auto* closed = std::get_if<DuelClosed>(&message)) {
    if (!inDuel(DuelState{.duel = closed->duel, .players = closed->players}, self_)) {
      return;
    }
    if (state_ && state_->duel != closed->duel) {
      return;
    }
    state_.reset();
    asking_.reset();
    answered_ = false;
    closed_ = *closed;
  }
}

void DuelParty::hostLeft() {
  state_.reset();
  asking_.reset();
  answered_ = false;
  cancelAsked_ = false;
}

std::optional<std::size_t> DuelParty::side() const {
  if (!state_) {
    return std::nullopt;
  }
  return state_->players[0] == self_ ? 0U : 1U;
}

std::optional<PlayerId> DuelParty::other() const {
  if (const auto own = side()) {
    return state_->players[1 - *own];
  }
  return asking_;
}

bool DuelParty::invited() const {
  return state_ && state_->phase == DuelPhase::Asked && side() == 1U;
}

bool DuelParty::asking() const {
  return asking_.has_value() || (state_ && state_->phase == DuelPhase::Asked && side() == 0U);
}

std::optional<DuelClosed> DuelParty::takeClosed() {
  return std::exchange(closed_, std::nullopt);
}

} // namespace dwe::game::coop
