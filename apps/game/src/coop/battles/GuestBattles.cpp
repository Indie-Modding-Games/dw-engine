// An engine addition: the original has no online play (docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/GuestBattles.hpp"

#include <CoreLog.hpp>
#include <EventBus.hpp>
#include <FieldParts.hpp>
#include <InputState.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

#include "battle/screen/BattleScreen.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/battles/BattleSpoils.hpp"
#include "coop/battles/CoopBattleEvents.hpp"
#include "coop/world/CoopWorld.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {
namespace {

namespace coop = game::coop;

// How often the guest checks its partner's offer for the host's battles (20 times a second at 60
// ticks).
constexpr std::uint64_t OfferTicks = 3;

std::string runnerName(coop::PlayerId runner) {
  return runner == coop::HostPlayerId ? std::string{"the host"}
                                      : std::format("player {}'s game", runner);
}

void forgetShown(GuestBattleState& s) {
  s.followed.watching = false;
  s.scene.forgetFrame();
  s.followed.fighters.clear();
  s.followed.target.reset();
}

// The battle as this game draws it: a species it lacks shows its stand-in.
coop::BattleBegin drawable(coop::BattleBegin begin, const PlaySession& play) {
  const SpeciesLooks& looks = play.scene().parts().actors.speciesModels.looks();
  for (std::string& species : begin.species) {
    species = looks.shownOf(species);
  }
  return begin;
}

void receive(GuestBattleState& s, const PlaySession& play, CoopBattleLink& link) {
  while (auto message = link.receiveBattle()) {
    std::visit(
        [&](const auto& received) {
          using Received = std::decay_t<decltype(received)>;
          if constexpr (std::is_same_v<Received, coop::BattleBegin>) {
            s.followed.mirror.receive(drawable(received, play));
          } else if constexpr (std::is_same_v<Received, coop::BattleRefused> ||
                               std::is_same_v<Received, coop::BattleFrame> ||
                               std::is_same_v<Received, coop::BattleEnd>) {
            s.followed.mirror.receive(received);
          }
        },
        *message);
  }
}

// A battle the guest's own story asked for: the host runs it, or it does not happen (one runs).
void askForHanded(GuestBattleState& s, PlaySession& play, CoopBattleLink& link) {
  auto handed = play.takeHandedBattle();
  if (!handed) {
    return;
  }
  coop::BattleMirror& mirror = s.followed.mirror;
  if (mirror.running() || mirror.pendingAsk()) {
    play.finishHandedBattle(game::story::BattleOutcome::Refused);
    return;
  }
  std::vector<std::int16_t> enemies;
  for (const std::int32_t npc : handed->npcs) {
    enemies.push_back(static_cast<std::int16_t>(npc));
  }
  if (handed->tamerless) {
    // One partner alone, nobody else fights or helps: the battle is this game's own.
    s.events->publish(CoopEnemiesRanHere{.enemies = std::move(enemies)});
    play.runHandedBattleHere();
    return;
  }
  coop::BattleAsk ask =
      mirror.ask(play.scene().field().terrain().mapId(), std::move(enemies), handed->fixedFight,
                 handed->predefined, profileOf(play.coopFighter()));
  s.asked = ask.ask;
  s.askedEnemies = ask.enemyNpcs;
  core::logInfo("coop: asked the host for battle {}", ask.ask);
  sendBattle(&link, std::move(ask));
}

// The guest offers its partner for the host's battles while it stands on the host's map, free of
// menus, scenes and battles (docs/architecture/coop-combat.md §3); checked a few times a
// second, sent when it changes.
void sendOffer(GuestBattleState& s, PlaySession& play, CoopBattleLink& link) {
  if (s.ticks % OfferTicks != 0) {
    return;
  }
  coop::BattleMirror& mirror = s.followed.mirror;
  const bool available = mirror.partnerFree(!play.coopBattleBlocked()) &&
                         !play.heldForCoopBattle() && !play.localScreensBusy() &&
                         coopPlayerHere(play.scene().field(), s.here, s.runner);
  if (auto offer =
          mirror.offer(available, profileOf(play.coopFighter()), play.partnerDeathHoldsBattles())) {
    sendBattle(&link, std::move(*offer));
  }
}

void followRefusal(GuestBattleState& s, PlaySession& play) {
  const auto refused = s.followed.mirror.takeRefused();
  if (!refused) {
    return;
  }
  s.asked.reset();
  if (refused->reason == coop::BattleRefusal::PartnerDying) {
    core::logInfo("coop: the host refused battle {}: a partner is being reborn", refused->ask);
    s.events->publish(CoopBattleNoticed{.text = CoopBattleWaitsRebirthText});
    play.finishHandedBattle(game::story::BattleOutcome::Refused);
  } else if (refused->reason == coop::BattleRefusal::Busy) {
    // Another battle runs in the world (this player watches and helps in that one), or its
    // enemies are already gone from the host's map.
    core::logInfo("coop: the host refused battle {}: another one runs or its enemies are gone",
                  refused->ask);
    play.finishHandedBattle(game::story::BattleOutcome::Refused);
  } else {
    // The host left the map or could not start it: the battle is this game's own, solo.
    core::logInfo("coop: the host refused battle {}: it runs here", refused->ask);
    s.events->publish(CoopEnemiesRanHere{.enemies = s.askedEnemies});
    play.runHandedBattleHere();
  }
}

void followPurse(GuestBattleState& s, PlaySession& play) {
  const auto& frame = s.followed.mirror.frame();
  if (!frame) {
    return;
  }
  for (const std::string& item :
       s.followed.purse.due(frame->throws, s.followed.mirror.self(), frame->frame)) {
    if (!play.takeCoopItem(item)) {
      core::logWarning("coop: the host threw {} for this player, which its bag no longer has",
                       item);
    }
  }
}

void noteBegin(GuestBattleState& s, const coop::BattleBegin& begin) {
  const coop::PlayerId self = s.followed.mirror.self();
  // A duel is nobody's story battle and leaves nothing to take back; only its two players see it.
  s.duelShown = begin.duelRival.has_value();
  s.ownBattle = !s.duelShown && begin.starter == self && s.asked && *s.asked == begin.ask;
  if (s.ownBattle) {
    s.asked.reset();
  }
  s.allyBattle = !s.duelShown && std::ranges::contains(begin.allies, self);
  s.battleMap = begin.mapId;
  s.battleNpcs.clear();
  for (const std::int16_t npc : begin.enemyNpcs) {
    if (npc >= 0) {
      s.battleNpcs.push_back(static_cast<std::size_t>(npc));
    }
  }
  s.followed.target.reset();
}

// A battle not this player's to watch leaves its field going on (its partner, when it joined,
// still fights).
bool watches(const GuestBattleState& s, PlaySession& play, const coop::BattleBegin& begin) {
  const coop::PlayerId self = s.followed.mirror.self();
  const bool mapChanging = play.scene().field().transition().mapChangePending();
  if (s.duelShown) {
    return (begin.starter == self || begin.duelRival == self) && !mapChanging;
  }
  return watchesBattle({.ownBattle = s.ownBattle,
                        .sameMap = begin.mapId == play.scene().field().terrain().mapId(),
                        .mapChanging = mapChanging,
                        .soloBattle = play.battleScreen().active(),
                        .asleep = play.asleep()});
}

void startShowing(GuestBattleState& s, PlaySession& play, const coop::BattleBegin& begin) {
  noteBegin(s, begin);
  s.followed.watching = watches(s, play, begin);
  if (!s.followed.watching) {
    core::logInfo("coop: battle {} began on {} away from this player", begin.battle,
                  runnerName(s.runner));
    return;
  }
  s.followed.fixedFight = begin.fixedFight;
  s.followed.folder = begin.folder;
  s.followed.partner = play.coopBattleFighter();
  core::logInfo("coop: battle {} began on {}; this player {}", begin.battle, runnerName(s.runner),
                s.duelShown    ? "duels"
                : s.ownBattle  ? "commands its partner"
                : s.allyBattle ? "commands its partner beside the runner's"
                               : "helps");
  play.holdForCoopBattle(true);
  // The fighting partner is the starter's: this player's own, or the one this scene draws for it.
  play.scene().parts().battle.fighters.setBattlePartner(
      begin.starter == s.followed.mirror.self()
          ? std::nullopt
          : std::optional<game::field::PlayerId>{begin.starter});
  s.followed.fighters.clear();
  s.scene.start(play, begin);
  s.document.publish();
}

void takeOffBeaten(GuestBattleState& s, PlaySession& play, const coop::BattleEnd& end) {
  for (const std::size_t npc :
       coopBeatenNpcsHere(end, s.battleMap, play.scene().field().terrain().mapId())) {
    static_cast<void>(play.scene().field().npcs().absences().takeOffUntilReload(
        npc, game::field::NpcAbsence::Beaten));
  }
  play.endEventOfGoneNpc();
  s.battleMap.clear();
  s.battleNpcs.clear();
}

// What the battle left this player's partner, when it fought (its own battle, or beside the host's
// partner): the host's world kept the bits and the drops.
void applySpoils(const GuestBattleState& s, PlaySession& play, const coop::BattleEnd& end) {
  if (!end.spoils || (!s.ownBattle && !s.allyBattle)) {
    return;
  }
  if (!coop::spoilsInRange(*end.spoils)) {
    core::logWarning("coop: battle {} left the partner values out of range, not applied",
                     end.battle);
    return;
  }
  if (auto applied = play.applyCoopSpoils(
          resultOf(*end.spoils, end.outcome, std::string{play.partnerSpecies()}));
      !applied) {
    core::logWarning("coop: the battle's result was not applied: {}", applied.error().message);
  }
}

void stopShowing(GuestBattleState& s, PlaySession& play, const coop::BattleEnd& end) {
  s.scene.stop(play);
  play.scene().parts().battle.fighters.releaseFighters(s.followed.fixedFight);
  s.scene.lookBack(play);
  takeOffBeaten(s, play, end);
  play.holdForCoopBattle(false);
  play.scene().parts().battle.fighters.setBattlePartner(std::nullopt);
  applySpoils(s, play, end);
  if (s.ownBattle) {
    play.finishHandedBattle(storyOutcomeOf(end.outcome));
  }
  core::logInfo("coop: battle {} ended", end.battle);
  s.ownBattle = false;
  s.allyBattle = false;
  s.duelShown = false;
  forgetShown(s);
  s.document.hide();
}

// This player's map changes under the host's battle (a warp, a script): it stops watching and goes;
// the host's battle makes its partner run off (withdrawAlly) and its end still brings the result.
void walkAway(GuestBattleState& s, PlaySession& play) {
  core::logInfo("coop: this player left the host's battle for another map");
  s.scene.stop(play);
  play.scene().parts().battle.fighters.releaseFighters(s.followed.fixedFight);
  s.scene.lookBack(play);
  play.holdForCoopBattle(false);
  play.scene().parts().battle.fighters.setBattlePartner(std::nullopt);
  forgetShown(s);
  s.followed.actions.clear();
  s.document.hide();
}

void followEnd(GuestBattleState& s, PlaySession& play) {
  const auto ended = s.followed.mirror.takeEnded();
  if (!ended) {
    return;
  }
  if (s.followed.watching) {
    stopShowing(s, play, *ended);
    return;
  }
  core::logInfo("coop: battle {} ended elsewhere", ended->battle);
  if (!play.scene().field().transition().mapChangePending()) {
    takeOffBeaten(s, play, *ended);
  }
  applySpoils(s, play, *ended);
  s.allyBattle = false;
  s.duelShown = false;
}

void showRunning(GuestBattleState& s, PlaySession& play) {
  const bool running = s.followed.mirror.running().has_value();
  if (running && s.followed.watching && !s.ownBattle &&
      play.scene().field().transition().mapChangePending()) {
    walkAway(s, play);
  }
  if (running && s.followed.watching) {
    if (s.scene.show(play, s.duelShown)) {
      s.document.publish();
    }
    s.document.stepHud();
  }
}

void followBattle(GuestBattleState& s, PlaySession& play, CoopBattleLink& link) {
  receive(s, play, link);
  askForHanded(s, play, link);
  sendOffer(s, play, link);
  followRefusal(s, play);
  if (const auto began = s.followed.mirror.takeBegan()) {
    s.followed.purse.reset();
    startShowing(s, play, *began);
  }
  followPurse(s, play);
  for (coop::BattleAction& action : std::exchange(s.followed.actions, {})) {
    sendBattle(&link, std::move(action));
  }
  showRunning(s, play);
  followEnd(s, play);
  const bool sameMap = s.battleMap == play.scene().field().terrain().mapId();
  play.leaveFightersBe(coopFightersLeftBe(s.followed.mirror.running().has_value(),
                                          s.followed.watching, s.duelShown, sameMap)
                           ? s.battleNpcs
                           : std::vector<std::size_t>{});
}

// A new runner (the host, or another map's lead): what this guest followed of the last one goes
// unless it still waits for or shows its battle.
void followRunner(GuestBattleState& s, coop::PlayerId runner, coop::PlayerId self) {
  if (runner == s.runner) {
    return;
  }
  s.runner = runner;
  coop::BattleMirror& mirror = s.followed.mirror;
  if (!mirror.pendingAsk() && !(mirror.running() && s.followed.watching)) {
    mirror = coop::BattleMirror{self};
    s.followed.watching = false;
  }
}

// A battle the guest's story starts is shared while the runner stands on its map (#351);
// elsewhere it is a solo battle of the guest's own game, asked of the host first on a map shared
// with another guest, so one enemy is not fought twice (#450).
void handOver(GuestBattleState& s, PlaySession& play) {
  const bool runnerHere = coopPlayerHere(play.scene().field(), s.here, s.runner);
  const bool handOver = !play.battleScreen().active() && (runnerHere || s.roamShared);
  play.handBattlesToHost(handOver);
  play.holdCoopBattles(handOver && runnerHere && play.partnerDying());
  if (play.takeHeldCoopBattle()) {
    s.events->publish(CoopBattleNoticed{.text = CoopBattleWaitsRebirthText});
  }
}

} // namespace

void GuestBattles::tick(const BattleTick& tick, const CoopBattlePeer& runner, coop::PlayerId self,
                        const CoopBattleLabelOf& labelOf) {
  GuestBattleState& s = state_;
  PlaySession& play = tick.play;
  s.here.assign(tick.here.begin(), tick.here.end());
  s.ticks = tick.tick;
  s.document.bind(&play, labelOf, tick.tick);
  s.commands.bind(&play);
  followRunner(s, runner.id, self);
  handOver(s, play);
  coop::BattleMirror& mirror = s.followed.mirror;
  if (mirror.self() != self && !mirror.running() && !mirror.pendingAsk()) {
    mirror = coop::BattleMirror{self};
  }
  if (runner.bridge != nullptr) {
    followBattle(s, play, *runner.bridge);
  }
}

void GuestBattles::dropWhenAlone(PlaySession& play) {
  const coop::BattleMirror& mirror = state_.followed.mirror;
  if (mirror.running() || mirror.pendingAsk() || play.heldForCoopBattle() || state_.ownBattle) {
    hostLeft(&play);
  }
}

void GuestBattles::hostLeft(PlaySession* play) {
  GuestBattleState& s = state_;
  const coop::BattleMirror::Dropped dropped = s.followed.mirror.hostLeft();
  if (play != nullptr) {
    s.scene.lookBack(*play);
    if ((dropped.battle && s.followed.watching) || play->heldForCoopBattle()) {
      s.scene.stop(*play);
      play->scene().parts().battle.fighters.releaseFighters();
      play->holdForCoopBattle(false);
      play->scene().parts().battle.fighters.setBattlePartner(std::nullopt);
    }
    if (s.ownBattle) {
      // Its battle went with the host's game: the story goes on as if none began.
      play->finishHandedBattle(game::story::BattleOutcome::NotStarted);
    } else if (dropped.ask) {
      // Asked and not begun: this game runs it, solo.
      s.events->publish(CoopEnemiesRanHere{.enemies = s.askedEnemies});
      play->runHandedBattleHere();
    }
  }
  s.asked.reset();
  s.ownBattle = false;
  s.allyBattle = false;
  s.duelShown = false;
  s.followed.watching = false;
  s.scene.forgetFrame();
  s.followed.fighters.clear();
  s.followed.actions.clear();
  s.followed.purse.reset();
  s.document.hide();
}

std::vector<coop::PlayerId> GuestBattles::hiddenPartners() const {
  const auto& running = state_.followed.mirror.running();
  if (!running || !running->duelRival || state_.followed.watching) {
    return {};
  }
  return {running->starter, *running->duelRival};
}

void GuestBattles::reset() {
  GuestBattleState& s = state_;
  FollowedBattle& followed = s.followed;
  followed.mirror = coop::BattleMirror{followed.mirror.self()};
  s.asked.reset();
  s.ownBattle = false;
  s.allyBattle = false;
  s.duelShown = false;
  followed.watching = false;
  followed.fighters.clear();
  followed.target.reset();
  followed.purse.reset();
  followed.actions.clear();
  s.scene.reset();
  s.document.hide();
}

} // namespace dwe::app
