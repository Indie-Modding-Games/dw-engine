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
#include "play/session/PlaySession.hpp"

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

void showDocument(CoopDuelState& s, bool captures) {
  if (s.documentCaptures == captures && s.ui->isVisible(CoopDuelDocument)) {
    return;
  }
  if (s.documentCaptures) {
    s.ui->hide(CoopDuelDocument);
  }
  s.ui->show(CoopDuelDocument, captures);
  s.documentCaptures = captures;
}

void hideDocument(CoopDuelState& s) {
  if (!s.documentCaptures) {
    return;
  }
  s.documentCaptures.reset();
  s.ui->setSetting("coop_duel.shown", false);
  s.ui->hide(CoopDuelDocument);
}

void noticeOf(CoopDuelState& s, const coop::DuelClosed& closed, bool watching) {
  const coop::PlayerId self = s.party ? s.party->self() : coop::HostPlayerId;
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
    s.notice = CoopDuelNotice{.key = "coop_duel.notice.missed", .player = other};
    return;
  }
  if (closed.outcome == coop::DuelOutcome::Left && !aboutSelf && !watching && s.wasFighting) {
    s.notice = CoopDuelNotice{.key = "coop_duel.notice.left_won", .player = closed.by};
    return;
  }
  s.notice = CoopDuelNotice{.key = duelNoticeKey(closed.outcome, aboutSelf, watching),
                            .player = aboutSelf ? other : closed.by};
}

void deliver(CoopDuelState& s, std::vector<coop::DuelMail> mails) {
  for (coop::DuelMail& mail : mails) {
    const auto* closed = std::get_if<coop::DuelClosed>(&mail.message);
    if (closed != nullptr && s.spectated && s.spectated->duel == closed->duel) {
      // The host watched it: it hears how it ended too, once.
      s.spectated.reset();
      noticeOf(s, *closed, true);
    }
    if (s.party && mail.to == s.party->self()) {
      s.party->receive(mail.message);
    } else {
      s.outbox.push_back(std::move(mail));
    }
  }
}

void toBroker(CoopDuelState& s, coop::PlayerId from, const coop::Message& message) {
  deliver(s, s.broker.receive(from, message, s.world, s.arena, s.ticks));
}

void fromParty(CoopDuelState& s, std::optional<coop::Message> message) {
  if (message) {
    s.ownOut.push_back(std::move(*message));
  }
}

void receive(CoopDuelState& s, std::span<const CoopTradeLink> links) {
  for (const CoopTradeLink& link : links) {
    while (auto message = link.bridge->receiveDuel()) {
      if (s.role == CoopDuelRole::Host) {
        toBroker(s, link.player, *message);
      } else {
        s.party->receive(*message);
      }
    }
  }
}

void flush(CoopDuelState& s, std::span<const CoopTradeLink> links) {
  const auto send = [&](coop::PlayerId to, const coop::Message& message) {
    const auto link =
        std::ranges::find_if(links, [&](const CoopTradeLink& each) { return each.player == to; });
    if (link == links.end()) {
      core::logWarning("coop: no link to player {} for a duel message", to);
    } else if (auto sent = link->bridge->send(message); !sent) {
      core::logWarning("coop: could not send a duel message: {}", sent.error().message);
    }
  };
  for (const coop::Message& message : std::exchange(s.ownOut, {})) {
    if (s.role == CoopDuelRole::Host) {
      toBroker(s, s.party->self(), message);
    } else {
      send(coop::HostPlayerId, message);
    }
  }
  for (const coop::DuelMail& mail : std::exchange(s.outbox, {})) {
    send(mail.to, mail.message);
  }
}

void hostTick(CoopDuelState& s, PlaySession& play) {
  deliver(s, s.broker.tick(s.world, s.arena, s.ticks));
  if (const auto forfeit = s.broker.takeForfeit()) {
    s.battles->concedeDuel(play, *forfeit);
  }
  if (const auto start = s.broker.takeStart()) {
    if (!s.battles->startDuel(play, *start)) {
      deliver(s, s.broker.failed(start->duel));
    } else if (!std::ranges::contains(start->players, s.party->self())) {
      s.spectated = SpectatedDuel{.duel = start->duel, .players = start->players};
    }
  }
  if (const auto ended = s.battles->takeDuelEnded()) {
    deliver(s, ended->failed ? s.broker.failed(ended->duel)
                             : s.broker.finished(ended->duel, ended->winner));
    if (s.spectated && s.spectated->duel == ended->duel) {
      s.spectated.reset();
    }
  }
}

std::optional<coop::PlayerId> nearest(const CoopDuelState& s, const PlaySession& play) {
  const FieldScene& scene = play.scene();
  std::vector<DuelCandidate> others;
  for (const game::field::PlayerId id : scene.coopPlayers()) {
    if (s.party && id == s.party->self()) {
      continue;
    }
    const auto pose = scene.coopDrawnPose(id);
    others.push_back({.player = id,
                      .body = pose ? std::optional{pose->position} : std::nullopt,
                      .partner = scene.coopDrawnPartnerAt(id)});
  }
  return nearestDuelist(scene.field().player().position, others);
}

void openMenu(CoopDuelState& s, const PlaySession& play) {
  if (!s.party || s.party->state() || s.party->asking() || !play.fieldRunning() ||
      play.fieldTookConfirm() || s.ui->capturesInput() ||
      CoopDuels::localBlock(play) != coop::DuelBlock::None) {
    return;
  }
  s.menuWith = nearest(s, play);
}

void publishWatching(CoopDuelState& s, const CoopDuels::LabelOf& label) {
  screens::ScreenSettings settings{
      {.name = "coop_duel.shown", .value = true},
      {.name = "coop_duel.phase", .value = std::string{"watching"}},
  };
  publishLabel(settings, "first", label(s.spectated->players[0]));
  publishLabel(settings, "second", label(s.spectated->players[1]));
  screens::publish(*s.ui, settings, CoopDuelRevisionSetting);
  showDocument(s, false);
}

void publish(CoopDuelState& s, const PlaySession& play, const CoopDuels::LabelOf& labelOf) {
  const CoopDuels::LabelOf label = [&](coop::PlayerId player) {
    return labelOf ? labelOf(player) : CoopPeerLabel{};
  };
  if (s.spectated && play.battleScreen().active()) {
    publishWatching(s, label);
    return;
  }
  std::string_view phase;
  std::optional<coop::PlayerId> other;
  if (s.menuWith) {
    phase = "menu";
    other = s.menuWith;
  } else if (s.party && s.party->invited()) {
    phase = "invited";
    other = s.party->other();
    if (!s.invitedAt || s.invitedAt->first != s.party->state()->duel) {
      s.invitedAt = std::pair{s.party->state()->duel, s.ticks};
    }
  } else if (s.party && s.party->asking()) {
    phase = "asking";
    other = s.party->other();
  }
  const bool free = !play.coopBattleBlocked() && !play.heldForCoopBattle() &&
                    (s.documentCaptures.has_value() || !s.ui->capturesInput());
  if (phase.empty() || !other || !free) {
    hideDocument(s);
    return;
  }
  s.lastOther = other;
  screens::ScreenSettings settings{
      {.name = "coop_duel.shown", .value = true},
      {.name = "coop_duel.phase", .value = std::string{phase}},
      {.name = "coop_duel.seconds",
       .value = static_cast<double>(s.invitedAt && phase == "invited"
                                        ? duelSecondsLeft(s.ticks - s.invitedAt->second)
                                        : coop::DuelAskSeconds)},
  };
  publishLabel(settings, "other", label(*other));
  screens::publish(*s.ui, settings, CoopDuelRevisionSetting);
  showDocument(s, true);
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
  CoopDuelState& s = state_;
  if (role == Role::None || links.empty()) {
    if (s.role != Role::None) {
      reset();
    }
    return;
  }
  s.role = role;
  s.play = &play;
  ++s.ticks;
  if (!s.party || s.party->self() != self) {
    s.party.emplace(self);
  }
  s.world.assign(world.begin(), world.end());
  const game::field::Field& field = play.scene().field();
  s.arena = field.mapChangePending() ? std::string{} : field.mapId();
  receive(s, links);
  // A challenge this player cannot take now is declined by its game, saying why.
  if (s.party->invited()) {
    if (const coop::DuelBlock block = localBlock(play); block != coop::DuelBlock::None) {
      fromParty(s, s.party->answer(false, duelOutcomeOf(block)));
    }
  }
  if (s.menuWith &&
      (localBlock(play) != coop::DuelBlock::None || s.party->state() || s.party->asking())) {
    s.menuWith.reset();
  }
  if (std::exchange(s.pressed, false)) {
    openMenu(s, play);
  }
  if (s.role == Role::Host) {
    hostTick(s, play);
  }
  flush(s, links);
  if (auto closed = s.party->takeClosed()) {
    noticeOf(s, *closed, false);
  }
  publish(s, play, labelOf);
  s.wasFighting = s.party->fighting();
}

bool CoopDuels::handle(const ui::UiCommand& command) {
  CoopDuelState& s = state_;
  const std::string_view name = command.name;
  if (name != CoopDuelChallengeCommand && name != CoopDuelAnswerCommand &&
      name != CoopDuelCancelCommand) {
    return false;
  }
  if (!s.party) {
    return true;
  }
  if (name == CoopDuelChallengeCommand) {
    const auto with = std::exchange(s.menuWith, std::nullopt);
    if (!with || s.play == nullptr) {
      return true;
    }
    if (const coop::DuelBlock block = localBlock(*s.play); block != coop::DuelBlock::None) {
      s.notice = Notice{.key = duelNoticeKey(duelOutcomeOf(block), true, false),
                        .player = s.party->self()};
      return true;
    }
    s.lastOther = with;
    fromParty(s, s.party->ask(*with));
  } else if (name == CoopDuelAnswerCommand) {
    const bool yes = std::holds_alternative<bool>(command.value) && std::get<bool>(command.value);
    fromParty(s, s.party->answer(yes));
  } else if (s.menuWith) {
    s.menuWith.reset();
  } else {
    fromParty(s, s.party->cancel());
  }
  return true;
}

void CoopDuels::press(const input::InputState& input, const PlaySession& play) {
  const CoopDuelState& s = state_;
  if (!s.party || s.role == Role::None || !input.wasPressedByKeyOrPad("confirm") ||
      !play.fieldRunning() || s.party->state() || s.party->asking() || s.menuWith) {
    return;
  }
  // The field takes the same press first: a talk or a look it starts keeps the menu shut.
  state_.pressed = true;
}

void CoopDuels::playerLeft(PlaySession* play, coop::PlayerId player) {
  CoopDuelState& s = state_;
  if (s.role != Role::Host) {
    return;
  }
  std::erase_if(s.world, [&](const coop::DuelPlace& place) { return place.player == player; });
  deliver(s, s.broker.leave(player));
  std::erase_if(s.outbox, [&](const coop::DuelMail& mail) { return mail.to == player; });
  if (const auto forfeit = s.broker.takeForfeit(); forfeit && play != nullptr) {
    s.battles->concedeDuel(*play, *forfeit);
  }
  if (!s.party) {
    return;
  }
  if (auto closed = s.party->takeClosed()) {
    noticeOf(s, *closed, false);
  }
}

void CoopDuels::hostLeft() {
  CoopDuelState& s = state_;
  if (s.party) {
    s.party->hostLeft();
    static_cast<void>(s.party->takeClosed());
  }
  s.ownOut.clear();
  s.menuWith.reset();
  s.invitedAt.reset();
  hideDocument(s);
}

void CoopDuels::reset() {
  CoopDuelState& s = state_;
  s.role = Role::None;
  s.play = nullptr;
  s.broker = {};
  s.world.clear();
  s.arena.clear();
  s.party.reset();
  s.ownOut.clear();
  s.outbox.clear();
  s.menuWith.reset();
  s.lastOther.reset();
  s.invitedAt.reset();
  s.spectated.reset();
  s.pressed = false;
  s.wasFighting = false;
  hideDocument(s);
}

} // namespace dwe::app
