#include "net/CoopPlaySync.hpp"

#include <CoreLog.hpp>
#include <FieldParts.hpp>

#include <algorithm>
#include <utility>

#include "common.hpp"
#include "coop/battle_view/CoopLeadBattles.hpp"
#include "coop/battles/CoopBattlesGateway.hpp"
#include "coop/duels/CoopDuels.hpp"
#include "coop/events/CoopEvents.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "coop/training/CoopTraining.hpp"
#include "coop/world/CoopSync.hpp"
#include "net/CoopSpeciesSync.hpp"
#include "play/session/PlaySession.hpp"
#include "routes/RouteRun.hpp"

namespace dwe::app {

namespace {

constexpr double CoopSleepWaitSeconds = 8.0;

// What the scenes play on the player and the partner, for the others' views; a battle draws its
// fighters itself (coop_battles.hpp).
CoopSceneClips sceneClipsOf(PlaySession& play, bool fighting) {
  if (fighting) {
    return {};
  }
  return {.player = play.scene().parts().actors.playerSceneClip.playerHeldClip(),
          .partner = play.scene().parts().actors.partnerSceneClip.partnerSceneClip()};
}

} // namespace

std::function<CoopPeerLabel(game::coop::PlayerId)> CoopPlaySync::labelFn() const {
  return [this](game::coop::PlayerId id) { return labelOf(ctx_, id); };
}

std::vector<GuestFieldIntent>
CoopPlaySync::before(PlaySession* play, const PlayerCommands& commands, std::uint64_t ticksRun) {
  // Each guest in play moves its own player in the host's field (#352).
  std::vector<GuestFieldIntent> guestIntents;
  if (ctx_.lobby.isHost()) {
    for (const CoopPeer& peer : ctx_.state.peers) {
      guestIntents.push_back(
          {.id = peer.id,
           .input = ctx_.players.next(peer.id, ticksRun).value_or(PlayerCommands{}).field});
    }
  }
  linked_ = !ctx_.state.peers.empty() && ctx_.lobby.connection().connected();
  if (linked_ && !ctx_.lobby.isHost()) {
    if (auto sent = bridgeOf(ctx_.state)->sendLocalField(commands); !sent) {
      core::logWarning("coop: could not send field input: {}", sent.error().message);
    }
  }
  if (ctx_.state.guestWorld && linked_) {
    applyCoopMove(play->scene(), *ctx_.state.guestWorld, play->ownDeathHoldsMap());
    if (ctx_.state.guestWorld->takeZoneChange()) {
      ctx_.hud.notice(CoopHostChangedZoneText, labelOf(ctx_, game::coop::HostPlayerId));
    }
  }
  return guestIntents;
}

void CoopPlaySync::after(PlaySession* play, std::uint64_t ticksRun) {
  share(play, ticksRun);
  syncWorld(play, ticksRun);
  shareEvents(play);
  shareBattles(play);
  shareTrades(play);
  sendSnapshot(play, ticksRun);
}

void CoopPlaySync::share(PlaySession* play, std::uint64_t ticksRun) {
  if (linked_) {
    shareCoopSpecies(ctx_, *play);
    std::vector<CoopOutgoing> outgoing;
    if (ctx_.state.hostWorld) {
      ctx_.state.hostWorld->setPartner(game::coop::HostPlayerId,
                                       std::string{play->partnerSpecies()});
      std::vector<game::coop::PlayerId> fighters = ctx_.battles.guest().fighting();
      if (play->battleScreen().active()) {
        fighters.push_back(game::coop::HostPlayerId);
      }
      ctx_.state.hostWorld->setBattle(std::move(fighters));
      outgoing =
          ctx_.state.hostWorld->tick(play->scene().field(), play->scene().queries().mapSerial(),
                                     play->scene().queries().mapArrival().exit, ctx_.state.now);
      const auto away = ctx_.state.hostWorld->away(play->scene().field().terrain().mapId());
      for (const game::field::PlayerId id : play->scene().parts().coop.coopViews.coopPlayers()) {
        play->scene().parts().coop.coopBodies.showCoopGuest(id, !std::ranges::contains(away, id));
      }
    } else if (ctx_.state.guestWorld) {
      ctx_.state.guestWorld->setFighting(play->battleScreen().active());
      if (auto state = ctx_.state.guestWorld->report(
              play->scene().field(), play->scene().parts().coop.coopViews.movingCoopSelf(),
              ticksRun,
              play->ownDeathHoldsMap() || play->scene().parts().queries.stage().sceneryHidden,
              sceneClipsOf(*play, play->heldForCoopBattle()))) {
        outgoing.push_back({.to = game::coop::HostPlayerId, .message = std::move(*state)});
      }
      if (auto form = ctx_.state.guestWorld->partnerForm(play->partnerSpecies(), ticksRun)) {
        outgoing.push_back({.to = game::coop::HostPlayerId, .message = std::move(*form)});
      }
      if (auto npcs = ctx_.state.guestWorld->leadNpcs(play->scene().field(), ticksRun)) {
        outgoing.push_back({.to = game::coop::HostPlayerId, .message = std::move(*npcs)});
      }
    }
    // The world's interactions (#357): what this game changed of the shared world, and the
    // others' changes into it, through the host.
    CoopWorldView worldView = play->takeCoopWorld();
    CoopWorldShare worldShare = ctx_.state.hostWorld    ? ctx_.state.hostWorld->share(worldView)
                                : ctx_.state.guestWorld ? ctx_.state.guestWorld->share(worldView)
                                                        : CoopWorldShare{};
    applyCoopMapEdits(play->scene(), worldShare);
    play->followCoopFacts(worldShare.facts, worldShare.ownFacts);
    outgoing.insert(outgoing.end(), std::make_move_iterator(worldShare.out.begin()),
                    std::make_move_iterator(worldShare.out.end()));
    // Each message goes to the player it is for: a guest's own bridge on the host, the
    // host's on a guest.
    for (const CoopOutgoing& message : outgoing) {
      const auto peer = std::ranges::find_if(ctx_.state.peers, [&](const CoopPeer& candidate) {
        return !ctx_.lobby.isHost() || candidate.id == message.to;
      });
      if (peer == ctx_.state.peers.end()) {
        continue;
      }
      if (auto sent = peer->bridge->send(message.message); !sent) {
        core::logWarning("coop: could not send to player {}: {}", message.to, sent.error().message);
      }
    }
  }
}

void CoopPlaySync::syncWorld(PlaySession* play, std::uint64_t ticksRun) {
  if (linked_ && ctx_.lobby.isHost()) {
    const CoopPeerSet watched = peerSetOf(ctx_.state);
    for (const std::string& line :
         ctx_.sync.hostTick(play->scene().field(), ctx_.state.worldTick, watched, ctx_.state.now,
                            ctx_.state.hostWorld ? &ctx_.state.hostWorld->authority() : nullptr)) {
      core::logInfo("coop sync: {}", line);
    }
  } else if (linked_ && ctx_.state.guestWorld) {
    const auto presented = bridgeOf(ctx_.state)->hostView().presentedWorld(ctx_.state.now);
    ctx_.sync.guestTick(play->scene().field(), presented ? &*presented : nullptr,
                        ctx_.state.guestWorld->self(), *bridgeOf(ctx_.state), ticksRun);
  }
  // One clock for the world, the host's, with its weather (#455), and who of the players
  // trains (#365).
  if (linked_ && ctx_.lobby.isHost()) {
    const CoopPeerSet trainees = peerSetOf(ctx_.state);
    ctx_.training.shareWeather(play->scene().parts().look.weather.weatherRoll());
    ctx_.training.hostTick(play->gameSession(), play->trainingCourse(), trainees, TickSeconds,
                           play->asleep());
  } else if (linked_ && ctx_.state.guestWorld) {
    ctx_.training.guestTick(play->gameSession(), play->trainingCourse(),
                            ctx_.state.guestWorld->self(), *bridgeOf(ctx_.state), TickSeconds,
                            play->asleep());
    play->scene().parts().look.weather.followWeather(ctx_.training.hostWeather());
  }
}

void CoopPlaySync::shareEvents(PlaySession* play) {
  play->setGymGate(linked_ && (ctx_.lobby.isHost() || ctx_.state.guestWorld) ? &ctx_.training
                                                                             : nullptr);
  // An event starts once in the shared world: the NPCs in the others' events are left be.
  if (linked_ && (ctx_.lobby.isHost() || ctx_.state.guestWorld)) {
    const std::string_view eventMap = play->scene().field().terrain().mapId();
    const std::optional<CoopEvent> ownEvent =
        play->eventNpc().and_then([&](std::int32_t npc) -> std::optional<CoopEvent> {
          if (!std::in_range<std::uint16_t>(npc)) {
            return std::nullopt;
          }
          return CoopEvent{.mapId = std::string{eventMap}, .npc = static_cast<std::uint16_t>(npc)};
        });
    game::coop::PlayerId self = game::coop::HostPlayerId;
    if (ctx_.lobby.isHost()) {
      ctx_.events.hostTick(ownEvent, peerSetOf(ctx_.state));
    } else {
      self = ctx_.state.guestWorld->self();
      ctx_.events.guestTick(ownEvent, self, *bridgeOf(ctx_.state));
    }
    play->leaveNpcsBe(ctx_.events.heldByOthers(self, eventMap));
  }
  if (linked_ && play->sleepWaitsForWorld() != ctx_.state.sleepWaitShown) {
    ctx_.state.sleepWaitShown = !ctx_.state.sleepWaitShown;
    if (ctx_.state.sleepWaitShown) {
      ctx_.hud.notice(CoopSleepWaitText, {}, CoopSleepWaitSeconds);
    }
  }
  if (linked_ && ctx_.training.takeClockNotice()) {
    ctx_.hud.notice(CoopTrainingClockText);
  }
  if (const auto notice = ctx_.training.takeNotice(); linked_ && notice) {
    if (notice->text == CoopTrainingLeadText) {
      ctx_.hud.noticeNext(notice->text, notice->label);
    } else {
      ctx_.hud.notice(notice->text, notice->label);
    }
  }
}

CoopLeadBattles::Part CoopPlaySync::leadBattles(PlaySession* play, const std::string& coopMap,
                                                std::vector<game::coop::PlayerId>& coopHere) {
  CoopLeadBattles::Part leadPart = CoopLeadBattles::Part::None;
  if (linked_ && ctx_.state.guestWorld) {
    const bool changing = play->scene().field().transition().mapChangePending();
    leadPart = ctx_.leadBattles.update(
        {.self = ctx_.state.guestWorld->self(),
         .roamsFree = ctx_.lobby.options().coopRoam() == game::coop::CoopRoam::Free,
         .map = changing ? std::string_view{} : std::string_view{coopMap},
         .lead = ctx_.state.guestWorld->session().leadOf(coopMap),
         .hostHere = ctx_.state.guestWorld->session().hostOn(coopMap),
         .shared = ctx_.state.guestWorld->session().sharesMap(coopMap),
         .guests = ctx_.state.guestWorld->session().otherGuests(),
         .busy = play->battleScreen().active() || ctx_.battles.host().runsBattle() ||
                 ctx_.battles.guest().followsBattle(),
         .waiting = ctx_.battles.guest().followsBattle()},
        ctx_.state.guestWorld->takeLeadBattles(), ctx_.state.now,
        [&](const game::coop::Message& message) { return bridgeOf(ctx_.state)->send(message); });
    if (ctx_.leadBattles.takeRunnerLost()) {
      ctx_.battles.guest().hostLeft(play);
    }
    for (const game::coop::PlayerId gone : ctx_.leadBattles.takeGone()) {
      ctx_.battles.guestLeft(gone);
    }
    if (leadPart != CoopLeadBattles::Part::None) {
      coopHere = ctx_.state.guestWorld->session().playersOn(coopMap);
      while (bridgeOf(ctx_.state)->receiveBattle()) {
      }
    }
  }
  return leadPart;
}

void CoopPlaySync::shareBattles(PlaySession* play) {
  // Who stands on this game's map: the host's authority, or a guest's newest snapshot.
  const std::string& coopMap = play->scene().field().terrain().mapId();
  std::vector<game::coop::PlayerId> coopHere =
      !linked_               ? std::vector<game::coop::PlayerId>{}
      : ctx_.state.hostWorld ? ctx_.state.hostWorld->playersOn(coopMap)
                             : bridgeOf(ctx_.state)->hostView().playersOn(coopMap);
  const CoopLeadBattles::Part leadPart = leadBattles(play, coopMap, coopHere);
  if (const auto fell = std::exchange(ctx_.state.fell, std::nullopt)) {
    if (!linked_ || !ctx_.lobby.isHost()) {
      core::logWarning("coop fell: only the host of a co-op game runs its battles");
    } else if (!play->battleScreen().debug().defeatAlly(*fell)) {
      core::logWarning("coop fell: player {} has no partner in a running battle", *fell);
    } else {
      core::logInfo("coop fell: player {}'s partner falls", *fell);
    }
  }
  ctx_.battles.host().setEngagements(ctx_.state.hostWorld && ctx_.state.hostWorld->roam() ==
                                                                 game::coop::CoopRoam::Free
                                         ? &ctx_.state.hostWorld->freeRoam().engagements()
                                         : nullptr);
  const bool roamShared =
      ctx_.state.guestWorld && ctx_.lobby.options().coopRoam() == game::coop::CoopRoam::Free &&
      ctx_.state.guestWorld->session().sharesMap(play->scene().field().terrain().mapId());
  ctx_.battles.guest().setRoamShared(roamShared);
  play->battleScreen().options().setNpcsMirrored(
      roamShared &&
      !ctx_.state.guestWorld->session().leads(play->scene().field().terrain().mapId()));
  ctx_.battles.host().setSessionLevel(
      ctx_.state.guestWorld && ctx_.lobby.options().coopDifficulty()
          ? std::optional{coopLevelOf(*ctx_.lobby.options().coopDifficulty())}
          : std::nullopt);
  ctx_.battles.host().setApart(linked_ ? battlesApart(ctx_, leadPart == CoopLeadBattles::Part::Lead)
                                       : BattlesApart{});
  const auto peers = [&] {
    return leadPart != CoopLeadBattles::Part::None ? ctx_.leadBattles.peers()
                                                   : battlePeersOf(ctx_.state);
  };
  if (!linked_) {
    ctx_.battles.playAlone(*play, coopHere);
  } else if (ctx_.lobby.isHost() || leadPart == CoopLeadBattles::Part::Lead) {
    ctx_.battles.serve(*play, peers(), coopHere);
  } else {
    ctx_.battles.follow(*play, peers(),
                        ctx_.state.guestWorld ? ctx_.state.guestWorld->self()
                                              : game::coop::HostPlayerId,
                        coopHere, labelFn());
  }
  ctx_.bus.drain();
}

void CoopPlaySync::onEvent(const CoopBattleNoticed& noticed) {
  ctx_.hud.notice(noticed.text);
}

void CoopPlaySync::onEvent(const CoopEnemiesRanHere& ran) {
  if (ctx_.state.guestWorld) {
    ctx_.state.guestWorld->noteFought(ran.enemies);
  }
}

void CoopPlaySync::shareTrades(PlaySession* play) {
  // The trades: on the host, where every player of the session stands; a battle on the
  // host's map keeps everyone there busy (they fight or watch it).
  std::vector<game::coop::TradePlace> tradeWorld;
  if (linked_ && ctx_.state.hostWorld) {
    const bool battling = play->battleScreen().active();
    const std::string hostMap = play->scene().field().transition().mapChangePending()
                                    ? std::string{}
                                    : play->scene().field().terrain().mapId();
    for (const game::coop::PlayerRecord& record : ctx_.state.hostWorld->authority().players()) {
      std::string map = record.id == game::coop::HostPlayerId ? hostMap
                        : record.pose                         ? record.pose->mapId
                                                              : std::string{};
      // A player on a gym course trains on until its session ends (#365).
      const bool busy =
          (battling && !map.empty() && map == hostMap) || ctx_.training.training(record.id);
      tradeWorld.push_back({.player = record.id, .map = std::move(map), .busy = busy});
    }
  }
  // The host routes each guest's trade messages through that guest's link (two guests
  // trade through the host); a guest's one link goes to the host.
  const CoopPeerSet tradeLinks = linked_ ? peerSetOf(ctx_.state) : CoopPeerSet{};
  ctx_.trades.tick(*play, tradeLinks,
                   !linked_              ? CoopTrades::Role::None
                   : ctx_.lobby.isHost() ? CoopTrades::Role::Host
                                         : CoopTrades::Role::Guest,
                   ctx_.state.guestWorld ? ctx_.state.guestWorld->self() : game::coop::HostPlayerId,
                   tradeWorld, labelFn());
  if (auto notice = ctx_.trades.takeNotice()) {
    ctx_.hud.notice(notice->key, labelOf(ctx_, notice->player));
  }
  // The duels: on the host, what keeps each player of the session from one. A guest's own
  // game judges its sleep and rebirth; the host sees its battles and gym courses.
  const game::coop::PlayerId self =
      ctx_.state.guestWorld ? ctx_.state.guestWorld->self() : game::coop::HostPlayerId;
  const game::coop::SpeciesDesk& species = ctx_.lobby.species().desk();
  ctx_.duels.setApart(linked_ && species.apart(self));
  std::vector<game::coop::DuelPlace> duelWorld;
  for (const game::coop::TradePlace& place : tradeWorld) {
    duelWorld.push_back(
        {.player = place.player,
         .map = place.map,
         .block = place.player == game::coop::HostPlayerId ? ctx_.duels.localBlock(*play)
                  : species.apart(place.player)            ? game::coop::DuelBlock::Species
                  : place.busy && ctx_.training.training(place.player) ? game::coop::DuelBlock::Busy
                  : place.busy ? game::coop::DuelBlock::Battling
                               : game::coop::DuelBlock::None});
  }
  ctx_.duels.tick(*play, tradeLinks,
                  !linked_              ? CoopDuels::Role::None
                  : ctx_.lobby.isHost() ? CoopDuels::Role::Host
                                        : CoopDuels::Role::Guest,
                  ctx_.state.guestWorld ? ctx_.state.guestWorld->self() : game::coop::HostPlayerId,
                  duelWorld, labelFn());
  if (auto notice = ctx_.duels.takeNotice()) {
    ctx_.hud.notice(notice->key, labelOf(ctx_, notice->player));
  }
}

void CoopPlaySync::sendSnapshot(PlaySession* play, std::uint64_t ticksRun) {
  if (!linked_ || !ctx_.lobby.isHost() || ticksRun % 3 != 0) {
    return;
  }
  // One capture of the world for every guest, each told the newest of its own commands the host
  // took.
  const std::string& mapId = play->scene().field().terrain().mapId();
  auto snapshot = makeCoopSnapshot(play->scene().field(), mapId, ++ctx_.state.worldTick, 0,
                                   ctx_.state.hostWorld ? ctx_.state.hostWorld->away(mapId)
                                                        : std::vector<game::coop::PlayerId>{},
                                   sceneClipsOf(*play, play->battleScreen().active()));
  if (!snapshot) {
    core::logWarning("coop: could not capture world snapshot: {}", snapshot.error().message);
  }
  for (CoopPeer& peer : ctx_.state.peers) {
    if (!snapshot) {
      break;
    }
    snapshot->acknowledgedCommand = peer.controller->latestSequence().value_or(0);
    if (auto sent = peer.bridge->sendHostSnapshot(*snapshot); !sent) {
      core::logWarning("coop: could not send world snapshot to player {}: {}", peer.id,
                       sent.error().message);
    }
  }
  relayMapPlayers();
}

void CoopPlaySync::relayMapPlayers() {
  if (!ctx_.state.hostWorld) {
    return;
  }
  for (const CoopOutgoing& relay : ctx_.state.hostWorld->mapPlayers(ctx_.state.now)) {
    const auto peer = std::ranges::find(ctx_.state.peers, relay.to, &CoopPeer::id);
    if (peer == ctx_.state.peers.end()) {
      continue;
    }
    if (auto sent = peer->bridge->send(relay.message); !sent) {
      core::logWarning("coop: could not send map players to player {}: {}", relay.to,
                       sent.error().message);
    }
  }
}

void CoopPlaySync::press(const input::InputState& input, PlaySession& play) {
  ctx_.battles.guest().press(input);
  ctx_.trades.press(input, play);
  ctx_.duels.press(input, play);
}

bool CoopPlaySync::takes(contract::CommandId /*id*/) const {
  return ctx_.flow.playing() != nullptr;
}

void CoopPlaySync::act(contract::CommandId id, const ui::UiValue& value) {
  if (ctx_.flow.playing() != nullptr) {
    static_cast<void>(
        routeToFirst(id, value, ctx_.battles.guest().commands(), ctx_.trades, ctx_.duels));
  }
}

} // namespace dwe::app
