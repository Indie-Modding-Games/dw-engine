// The friendly duels between players of a co-op game (#458; apps/docs/architecture/coop-combat.md,
// "Friendly duels"): an engine addition, the original has no online play.
#include "coop/duels/CoopDuels.hpp"

#include <dwe/core/log.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <algorithm>
#include <utility>
#include <variant>

#include "coop/battles/HostBattles.hpp"
#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/duels/CoopDuelView.hpp"
#include "play_session.hpp"

namespace dwe::app {

namespace coop = game::coop;

namespace {

void publishLabel(screens::ScreenSettings& settings, std::string_view who,
                  const CoopPeerLabel& label) {
  const std::string prefix = "coop_duel." + std::string{who} + ".";
  settings.push_back({.name = prefix + "name", .value = label.name});
  settings.push_back({.name = prefix + "name_key", .value = label.key});
  settings.push_back({.name = prefix + "number", .value = static_cast<double>(label.number)});
}

} // namespace

coop::DuelBlock CoopDuels::localBlock(const PlaySession& play) {
  return duelBlockOf(
      {.battling = play.battleScreen().active() || play.heldForCoopBattle(),
       .asleep = play.asleep(),
       .partnerReborn = play.partnerDying() || play.ownDeathHoldsMap(),
       .busy = play.coopBattleBlocked() || play.localScreensBusy() || play.storyBusy()});
}

void CoopDuels::tick(PlaySession& play, std::span<const CoopTradeLink> links, Role role,
                     coop::PlayerId self, std::span<const coop::DuelPlace> world,
                     const LabelOf& labelOf) {
  if (role == Role::None || links.empty()) {
    if (role_ != Role::None) {
      reset();
    }
    return;
  }
  role_ = role;
  play_ = &play;
  ++ticks_;
  if (!party_ || party_->self() != self) {
    party_.emplace(self);
  }
  world_.assign(world.begin(), world.end());
  const game::field::Field& field = play.scene().field();
  arena_ = field.mapChangePending() ? std::string{} : field.mapId();
  for (const CoopTradeLink& link : links) {
    while (auto message = link.bridge->receiveDuel()) {
      if (role_ == Role::Host) {
        toBroker(link.player, *message);
      } else {
        party_->receive(*message);
      }
    }
  }
  // A challenge this player cannot take now is declined by its game, saying why.
  if (party_->invited()) {
    if (const coop::DuelBlock block = localBlock(play); block != coop::DuelBlock::None) {
      fromParty(party_->answer(false, duelOutcomeOf(block)));
    }
  }
  if (menuWith_ &&
      (localBlock(play) != coop::DuelBlock::None || party_->state() || party_->asking())) {
    menuWith_.reset();
  }
  if (std::exchange(pressed_, false)) {
    openMenu(play);
  }
  if (role_ == Role::Host) {
    hostTick(play);
  }
  flush(links);
  if (auto closed = party_->takeClosed()) {
    noticeOf(*closed, false);
  }
  publish(play, labelOf);
  wasFighting_ = party_->fighting();
}

void CoopDuels::hostTick(PlaySession& play) {
  deliver(broker_.tick(world_, arena_, ticks_));
  if (const auto forfeit = broker_.takeForfeit()) {
    battles_->concedeDuel(play, *forfeit);
  }
  if (const auto start = broker_.takeStart()) {
    if (!battles_->startDuel(play, *start)) {
      deliver(broker_.failed(start->duel));
    } else if (!std::ranges::contains(start->players, party_->self())) {
      spectated_ = start->duel;
      spectatedPlayers_ = start->players;
    }
  }
  if (const auto ended = battles_->takeDuelEnded()) {
    deliver(ended->failed ? broker_.failed(ended->duel)
                          : broker_.finished(ended->duel, ended->winner));
    if (spectated_ == ended->duel) {
      spectated_.reset();
    }
  }
}

bool CoopDuels::handle(const ui::UiCommand& command) {
  const std::string_view name = command.name;
  if (name != CoopDuelChallengeCommand && name != CoopDuelAnswerCommand &&
      name != CoopDuelCancelCommand) {
    return false;
  }
  if (!party_) {
    return true;
  }
  if (name == CoopDuelChallengeCommand) {
    const auto with = std::exchange(menuWith_, std::nullopt);
    if (!with || play_ == nullptr) {
      return true;
    }
    if (const coop::DuelBlock block = localBlock(*play_); block != coop::DuelBlock::None) {
      notice_ =
          Notice{.key = duelNoticeKey(duelOutcomeOf(block), true, false), .player = party_->self()};
      return true;
    }
    lastOther_ = with;
    fromParty(party_->ask(*with));
  } else if (name == CoopDuelAnswerCommand) {
    const bool yes = std::holds_alternative<bool>(command.value) && std::get<bool>(command.value);
    fromParty(party_->answer(yes));
  } else if (menuWith_) {
    menuWith_.reset();
  } else {
    fromParty(party_->cancel());
  }
  return true;
}

void CoopDuels::press(const input::InputState& input, const PlaySession& play) {
  if (!party_ || role_ == Role::None || !input.wasPressedByKeyOrPad("confirm") ||
      !play.fieldRunning() || party_->state() || party_->asking() || menuWith_) {
    return;
  }
  // The field takes the same press first: a talk or a look it starts keeps the menu shut.
  pressed_ = true;
}

void CoopDuels::openMenu(const PlaySession& play) {
  if (!party_ || party_->state() || party_->asking() || !play.fieldRunning() ||
      play.fieldTookConfirm() || ui_->capturesInput() ||
      localBlock(play) != coop::DuelBlock::None) {
    return;
  }
  menuWith_ = nearest(play);
}

std::optional<coop::PlayerId> CoopDuels::nearest(const PlaySession& play) const {
  const FieldScene& scene = play.scene();
  std::vector<DuelCandidate> others;
  for (const game::field::PlayerId id : scene.coopPlayers()) {
    if (party_ && id == party_->self()) {
      continue;
    }
    const auto pose = scene.coopDrawnPose(id);
    others.push_back({.player = id,
                      .body = pose ? std::optional{pose->position} : std::nullopt,
                      .partner = scene.coopDrawnPartnerAt(id)});
  }
  return nearestDuelist(scene.field().player().position, others);
}

void CoopDuels::playerLeft(PlaySession* play, coop::PlayerId player) {
  if (role_ != Role::Host) {
    return;
  }
  std::erase_if(world_, [&](const coop::DuelPlace& place) { return place.player == player; });
  deliver(broker_.leave(player));
  std::erase_if(outbox_, [&](const coop::DuelMail& mail) { return mail.to == player; });
  if (const auto forfeit = broker_.takeForfeit(); forfeit && play != nullptr) {
    battles_->concedeDuel(*play, *forfeit);
  }
  if (party_) {
    if (auto closed = party_->takeClosed()) {
      noticeOf(*closed, false);
    }
  }
}

void CoopDuels::hostLeft() {
  if (party_) {
    party_->hostLeft();
    static_cast<void>(party_->takeClosed());
  }
  ownOut_.clear();
  menuWith_.reset();
  invitedAt_.reset();
  hideDocument();
}

void CoopDuels::reset() {
  role_ = Role::None;
  play_ = nullptr;
  broker_ = {};
  world_.clear();
  arena_.clear();
  party_.reset();
  ownOut_.clear();
  outbox_.clear();
  menuWith_.reset();
  lastOther_.reset();
  invitedAt_.reset();
  spectated_.reset();
  pressed_ = false;
  wasFighting_ = false;
  hideDocument();
}

void CoopDuels::toBroker(coop::PlayerId from, const coop::Message& message) {
  deliver(broker_.receive(from, message, world_, arena_, ticks_));
}

void CoopDuels::deliver(std::vector<coop::DuelMail> mails) {
  for (coop::DuelMail& mail : mails) {
    const auto* closed = std::get_if<coop::DuelClosed>(&mail.message);
    if (closed != nullptr && spectated_ == closed->duel) {
      // The host watched it: it hears how it ended too, once.
      spectated_.reset();
      noticeOf(*closed, true);
    }
    if (party_ && mail.to == party_->self()) {
      party_->receive(mail.message);
    } else {
      outbox_.push_back(std::move(mail));
    }
  }
}

void CoopDuels::fromParty(std::optional<coop::Message> message) {
  if (message) {
    ownOut_.push_back(std::move(*message));
  }
}

void CoopDuels::flush(std::span<const CoopTradeLink> links) {
  const auto send = [&](coop::PlayerId to, const coop::Message& message) {
    const auto link =
        std::ranges::find_if(links, [&](const CoopTradeLink& each) { return each.player == to; });
    if (link == links.end()) {
      core::logWarning("coop: no link to player {} for a duel message", to);
    } else if (auto sent = link->bridge->send(message); !sent) {
      core::logWarning("coop: could not send a duel message: {}", sent.error().message);
    }
  };
  for (const coop::Message& message : std::exchange(ownOut_, {})) {
    if (role_ == Role::Host) {
      toBroker(party_->self(), message);
    } else {
      send(coop::HostPlayerId, message);
    }
  }
  for (const coop::DuelMail& mail : std::exchange(outbox_, {})) {
    send(mail.to, mail.message);
  }
}

void CoopDuels::noticeOf(const coop::DuelClosed& closed, bool watching) {
  const coop::PlayerId self = party_ ? party_->self() : coop::HostPlayerId;
  const bool aboutSelf = !watching && closed.by == self;
  const coop::PlayerId other = closed.players[0] == self ? closed.players[1] : closed.players[0];
  core::logInfo("coop: duel {} closed: outcome {} (player {})", closed.duel,
                static_cast<int>(closed.outcome), closed.by);
  if (closed.outcome == coop::DuelOutcome::Refused && aboutSelf) {
    return;
  }
  // A challenge this player's game declined for it: it hears who challenged it.
  if (aboutSelf && closed.players[1] == self && closed.outcome != coop::DuelOutcome::Won &&
      closed.outcome != coop::DuelOutcome::Left && closed.outcome != coop::DuelOutcome::Expired) {
    notice_ = Notice{.key = "coop_duel.notice.missed", .player = other};
    return;
  }
  if (closed.outcome == coop::DuelOutcome::Left && !aboutSelf && !watching && wasFighting_) {
    notice_ = Notice{.key = "coop_duel.notice.left_won", .player = closed.by};
    return;
  }
  notice_ = Notice{.key = duelNoticeKey(closed.outcome, aboutSelf, watching),
                   .player = aboutSelf ? other : closed.by};
}

void CoopDuels::publish(const PlaySession& play, const LabelOf& labelOf) {
  const auto label = [&](coop::PlayerId player) {
    return labelOf ? labelOf(player) : CoopPeerLabel{};
  };
  if (spectated_ && play.battleScreen().active()) {
    screens::ScreenSettings settings{
        {.name = "coop_duel.shown", .value = true},
        {.name = "coop_duel.phase", .value = std::string{"watching"}},
    };
    publishLabel(settings, "first", label(spectatedPlayers_[0]));
    publishLabel(settings, "second", label(spectatedPlayers_[1]));
    screens::publish(*ui_, settings, CoopDuelRevisionSetting);
    showDocument(false);
    return;
  }
  std::string_view phase;
  std::optional<coop::PlayerId> other;
  if (menuWith_) {
    phase = "menu";
    other = menuWith_;
  } else if (party_ && party_->invited()) {
    phase = "invited";
    other = party_->other();
    if (!invitedAt_ || invitedAt_->first != party_->state()->duel) {
      invitedAt_ = std::pair{party_->state()->duel, ticks_};
    }
  } else if (party_ && party_->asking()) {
    phase = "asking";
    other = party_->other();
  }
  const bool free = !play.coopBattleBlocked() && !play.heldForCoopBattle() &&
                    (documentCaptures_.has_value() || !ui_->capturesInput());
  if (phase.empty() || !other || !free) {
    hideDocument();
    return;
  }
  lastOther_ = other;
  screens::ScreenSettings settings{
      {.name = "coop_duel.shown", .value = true},
      {.name = "coop_duel.phase", .value = std::string{phase}},
      {.name = "coop_duel.seconds",
       .value = static_cast<double>(invitedAt_ && phase == "invited"
                                        ? duelSecondsLeft(ticks_ - invitedAt_->second)
                                        : coop::DuelAskSeconds)},
  };
  publishLabel(settings, "other", label(*other));
  screens::publish(*ui_, settings, CoopDuelRevisionSetting);
  showDocument(true);
}

void CoopDuels::showDocument(bool captures) {
  if (documentCaptures_ == captures && ui_->isVisible(CoopDuelDocument)) {
    return;
  }
  if (documentCaptures_) {
    ui_->hide(CoopDuelDocument);
  }
  ui_->show(CoopDuelDocument, captures);
  documentCaptures_ = captures;
}

void CoopDuels::hideDocument() {
  if (!documentCaptures_) {
    return;
  }
  documentCaptures_.reset();
  ui_->setSetting("coop_duel.shown", false);
  ui_->hide(CoopDuelDocument);
}

} // namespace dwe::app
