#include "net/CoopPeerSync.hpp"

#include <CoreLog.hpp>
#include <FieldParts.hpp>

#include <algorithm>

#include "coop/battle_view/CoopLeadBattles.hpp"
#include "coop/battles/CoopBattlesGateway.hpp"
#include "coop/duels/CoopDuels.hpp"
#include "coop/events/CoopEvents.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "coop/roam/CoopRoam.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "coop/training/CoopTraining.hpp"
#include "coop/world/CoopSync.hpp"
#include "core/ui/PlayerName.hpp"
#include "net/CoopNames.hpp"
#include "net/CoopSpeciesSync.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

void CoopPeerSync::tick() {
  PlaySession* play = ctx_.flow.playing();
  // Each bridge borrows a connection link, which is freed when its player leaves, the room
  // closes or another one opens, and serves the game being played. Drop it when either goes
  // (the title screen too) so it never polls a dead link; a new game or link gets a new one
  // below. On the host one guest leaving drops its bridge only: the others play on (#352).
  const Guests guestsIn = ctx_.lobby.isHost() ? ctx_.lobby.host().guests() : Guests{};
  if (dropGone(play, guestsIn) && ctx_.state.peers.empty()) {
    endLinks(play);
  }
  clearAfterGame(play);
  join(play, guestsIn);
  if (play != nullptr && !ctx_.state.peers.empty()) {
    drawStandIns(ctx_, *play);
  }
  shareName(play, guestsIn);
  refreshNames(guestsIn);
  attachGuests(play);
  poll(play);
}

bool CoopPeerSync::gone(const CoopPeer& peer, const PlaySession* play,
                        const Guests& guestsIn) const {
  if (play == nullptr || !ctx_.lobby.connection().connected()) {
    return true;
  }
  if (!ctx_.lobby.isHost()) {
    return ctx_.lobby.connection().link() == nullptr ||
           ctx_.lobby.connection().handover().linkGeneration() != peer.link;
  }
  return std::ranges::none_of(
      guestsIn, [&](const CoopConnection::Guest& guest) { return guest.generation == peer.link; });
}

bool CoopPeerSync::dropGone(PlaySession* play, const Guests& guestsIn) {
  bool dropped = false;
  for (auto peer = ctx_.state.peers.begin(); peer != ctx_.state.peers.end();) {
    if (!gone(*peer, play, guestsIn)) {
      ++peer;
      continue;
    }
    forget(*peer, play);
    peer = ctx_.state.peers.erase(peer);
    dropped = true;
  }
  return dropped;
}

// The player that went is gone everywhere: its slot, its record, its body and its partner
// (#355). A player that comes back joins as a new one.
void CoopPeerSync::forget(const CoopPeer& peer, PlaySession* play) {
  if (ctx_.lobby.isHost()) {
    ctx_.players.removeGuest(peer.id);
    if (ctx_.state.hostWorld) {
      ctx_.state.hostWorld->leave(peer.id);
    }
  }
  if (play != nullptr) {
    dropBodies(*play, peer.id);
  }
  ctx_.lobby.connection().handover().takeLinkBack(peer.link);
  core::logInfo("coop: player {} went, its gameplay bridge was dropped", peer.id);
  noticeLoss(peer, play);
}

// A battle under way may fight with a partner of theirs: those bodies go when it ends.
void CoopPeerSync::dropBodies(PlaySession& play, game::field::PlayerId gone) {
  const bool battling = play.battleScreen().active();
  for (const game::field::PlayerId id : play.scene().parts().coop.coopViews.coopPlayers()) {
    if (ctx_.lobby.isHost() && id != gone) {
      continue;
    }
    if (battling) {
      ctx_.state.leftBodies.insert(id);
    } else {
      play.scene().parts().coop.coopBodies.removeCoopPlayer(id);
    }
  }
}

void CoopPeerSync::noticeLoss(const CoopPeer& peer, PlaySession* play) {
  switch (coopLinkLoss(ctx_.lobby.isHost(), play != nullptr)) {
  case CoopLinkLoss::PeerLeft:
    ctx_.battles.guestLeft(peer.id);
    // A trade with that player closes; a swap the host applied for it is undone.
    ctx_.trades.playerLeft(peer.id);
    ctx_.duels.playerLeft(play, peer.id);
    ctx_.training.playerLeft(peer.id);
    ctx_.events.playerLeft(peer.id);
    ctx_.hud.notice(CoopDisconnectedText, peer.label);
    break;
  case CoopLinkLoss::HostLeft:
    ctx_.battles.guest().hostLeft(play);
    ctx_.leadBattles.reset();
    ctx_.trades.hostLeft();
    ctx_.duels.hostLeft();
    ctx_.state.hostLeft = true;
    break;
  case CoopLinkLoss::Quiet:
    break;
  }
}

void CoopPeerSync::endLinks(PlaySession* play) {
  if (play != nullptr) {
    play->scene().field().triggers().exits().hold(false);
    play->scene().field().stage().riders().clear();
    play->setCoopMapGate({});
    play->gameSession().world().setRoamsFree(false);
    dropStandIns(*play);
  }
  ctx_.whereabouts.reset();
  ctx_.state.nameSent.clear();
  if (ctx_.state.hostWorld) {
    ctx_.state.seatsKept = ctx_.state.hostWorld->freeRoam().seats();
  }
  ctx_.state.hostWorld.reset();
  ctx_.state.guestWorld.reset();
  ctx_.sync.reset();
  ctx_.training.reset();
  ctx_.events.reset();
  if (play != nullptr) {
    play->leaveNpcsBe({});
  }
  ctx_.lobby.connection().handover().takeLinkBack();
  core::logInfo("coop: the link or the game ended, the gameplay bridges were dropped");
  // A co-op game that ended (back to the title) ends its room: the others hear it leave
  // instead of waiting on a game that is gone.
  if (play == nullptr && ctx_.lobby.connection().connected()) {
    core::logInfo("coop: the co-op game ended, leaving the room");
    ctx_.lobby.leave();
  }
}

void CoopPeerSync::clearAfterGame(PlaySession* play) {
  if (play == nullptr) {
    ctx_.battles.reset();
    ctx_.leadBattles.reset();
    ctx_.trades.reset();
    ctx_.duels.reset();
    ctx_.state.leftBodies.clear();
  } else if (!ctx_.state.leftBodies.empty() && !play->battleScreen().active()) {
    for (const game::field::PlayerId id : ctx_.state.leftBodies) {
      play->scene().parts().coop.coopBodies.removeCoopPlayer(id);
    }
    ctx_.state.leftBodies.clear();
  }
}

void CoopPeerSync::join(PlaySession* play, const Guests& guestsIn) {
  // Only a game the room started joins it: a single-player game loaded while a room is still
  // open stays single-player (multiplayer.md, "Saves in co-op").
  const net::Millis joinedAt{static_cast<std::int64_t>(ctx_.platform.nowSeconds() * 1000.0)};
  if (play != nullptr && play->coopGame() && ctx_.lobby.connection().connected() &&
      ctx_.lobby.isHost()) {
    hostJoins(play, guestsIn, joinedAt);
  } else if (play != nullptr && play->coopGame() && ctx_.lobby.connection().connected() &&
             ctx_.state.peers.empty() && ctx_.lobby.connection().link() != nullptr) {
    guestJoins(play);
  }
}

void CoopPeerSync::hostJoins(PlaySession* play, const Guests& guestsIn, net::Millis joinedAt) {
  if (!ctx_.state.hostWorld) {
    ctx_.state.hostWorld.emplace(ownName(play), std::string{});
    ctx_.state.hostWorld->setRoam(
        ctx_.lobby.options().coopRoam().value_or(game::coop::CoopRoam::Free));
    ctx_.state.hostWorld->freeRoam().restoreSeats(std::exchange(ctx_.state.seatsKept, {}));
    play->gameSession().world().setRoamsFree(ctx_.state.hostWorld->roam() ==
                                             game::coop::CoopRoam::Free);
  }
  ctx_.state.hostWorld->freeRoam().setGroupMaps(
      [play](std::string_view to) { return play->coopGroupMap(to); });
  // A guest that picked its save while the game is under way gets the host's world as it is
  // now (#356): its game starts there, and it gets its bridge below as the others did.
  for (const game::coop::PlayerId id : ctx_.lobby.host().guestsWaitingForWorld()) {
    ReportSave saved;
    const auto world = play->reportSave(saved);
    if (!world) {
      // Nothing to save at this moment (a scene, a load): the next frame tries again.
      continue;
    }
    if (auto sent = ctx_.lobby.host().sendJoinInProgress(id, *world); !sent) {
      core::logWarning("coop: player {} could not join the game under way: {}", id,
                       sent.error().message);
    }
  }
  // Every guest in that was sent the host's world gets its bridge: the session's registry
  // takes the id its link welcomed it with.
  for (const CoopConnection::Guest& guest : guestsIn) {
    addGuest(play, guest, joinedAt);
  }
  std::ranges::sort(ctx_.state.peers, {}, &CoopPeer::id);
  std::vector<game::coop::PlayerId> coopSeats = ctx_.lobby.connection().seating().held();
  for (const CoopConnection::Guest& guest : guestsIn) {
    coopSeats.push_back(guest.id);
  }
  ctx_.state.hostWorld->freeRoam().keepSeats(coopSeats);
}

void CoopPeerSync::addGuest(PlaySession* play, const CoopConnection::Guest& guest,
                            net::Millis joinedAt) {
  if (std::ranges::any_of(ctx_.state.peers,
                          [&](const CoopPeer& peer) { return peer.link == guest.generation; }) ||
      !ctx_.lobby.host().guestStarted(guest.id)) {
    return;
  }
  const std::string name = guest.link->remoteName();
  const std::string partner{ctx_.lobby.host().partnerSpeciesOf(guest.id)};
  ctx_.state.leftBodies.erase(guest.id);
  const auto joined = ctx_.state.hostWorld->join(name, partner, joinedAt, guest.id);
  if (joined != guest.id) {
    core::logError("coop: the session could not take player {} as its link welcomed it", guest.id);
    return;
  }
  auto controller = std::make_unique<NetworkFieldController>();
  NetworkFieldController* raw = controller.get();
  if (!ctx_.players.addGuest(guest.id, name.empty() ? "Guest" : name, std::move(controller),
                             PlayerLink::Connected)) {
    core::logError("coop: the player registry rejected guest slot {}", guest.id);
    ctx_.state.hostWorld->leave(guest.id);
    return;
  }
  CoopPeer peer{.id = guest.id,
                .link = guest.generation,
                .name = name,
                .partner = partner,
                .controller = raw,
                .ownController = nullptr,
                .bridge = std::make_unique<CoopGameplayBridge>(*guest.link, *raw),
                .label = coopPlayerLabel(guest.id, name),
                .attachFailed = nullptr};
  // From here the bridge alone reads the link; the lobby draining it too starved the
  // bridge of snapshots and guest commands (remote players drew as bare shadows).
  ctx_.lobby.connection().handover().handLinkToPlay(guest.generation);
  if (const std::string mode = ctx_.lobby.host().saveModeOf(guest.id);
      !mode.empty() && mode != play->modeId()) {
    ctx_.hud.notice(CoopPlayerOtherVariantText, peer.label);
  } else if (ctx_.lobby.host().joinedLate(guest.id)) {
    // Joined or back after the game began (#356): the host's players hear it.
    ctx_.hud.notice(CoopJoinedText, peer.label);
  }
  core::logInfo("coop: guest commands now drive player {} in the host field", guest.id);
  ctx_.state.peers.push_back(std::move(peer));
  ctx_.state.nameSent.clear();
}

void CoopPeerSync::guestJoins(PlaySession* play) {
  auto controller = std::make_unique<NetworkFieldController>();
  NetworkFieldController* raw = controller.get();
  CoopPeer peer{.id = game::coop::HostPlayerId,
                .link = ctx_.lobby.connection().handover().linkGeneration(),
                .name = ctx_.lobby.connection().seating().remoteName(),
                .partner = std::string{ctx_.lobby.guest().remotePartnerSpecies()},
                .controller = raw,
                .ownController = std::move(controller),
                .bridge =
                    std::make_unique<CoopGameplayBridge>(*ctx_.lobby.connection().link(), *raw),
                .label = coopPeerLabel(false, ctx_.lobby.connection().seating().remoteName()),
                .attachFailed = nullptr};
  ctx_.state.guestWorld.emplace(ctx_.lobby.connection().link()->localPlayer());
  // Together the group goes where the host goes: the guest takes no exit of its own. In free
  // roam it goes where it likes, but a group map only while the host is there (#450).
  const bool freeRoam = ctx_.lobby.options().coopRoam() == game::coop::CoopRoam::Free;
  play->scene().field().triggers().exits().hold(!freeRoam);
  if (freeRoam) {
    play->setCoopMapGate([&guestWorld = ctx_.state.guestWorld, play](std::string_view to) {
      const auto& roster = guestWorld->roster();
      return coopMapOpenToGuest(play->coopGroupMap(to), roster ? &*roster : nullptr, to);
    });
  }
  core::logInfo("coop: joined the host's session as player {}",
                ctx_.lobby.connection().link()->localPlayer());
  ctx_.lobby.connection().handover().handLinkToPlay();
  ctx_.state.peers.push_back(std::move(peer));
}

void CoopPeerSync::attachGuests(PlaySession* play) {
  // Each guest and its partner in the host's field, in every game the bridges serve. The field
  // says what is missing (a pointer to the last game could match a new one at its address).
  // One guest a frame: loading its models takes a while on a slow machine, and the links of
  // the others must still hear from the host in between.
  if (play == nullptr || !ctx_.lobby.isHost()) {
    return;
  }
  for (CoopPeer& peer : ctx_.state.peers) {
    if (attach(peer, *play)) {
      break;
    }
  }
}

bool CoopPeerSync::attach(CoopPeer& peer, PlaySession& play) {
  if (const game::coop::PlayerRecord* record =
          ctx_.state.hostWorld ? ctx_.state.hostWorld->authority().find(peer.id) : nullptr;
      record != nullptr && !record->partnerSpecies.empty() &&
      record->partnerSpecies != peer.partner) {
    peer.partner = record->partnerSpecies;
    peer.attachFailed = nullptr;
  }
  if (peer.attachFailed == &play) {
    return false;
  }
  const game::field::Field& field = play.scene().field();
  // In free roam the host's field holds only the guests on its map (#450).
  if (ctx_.state.hostWorld && !ctx_.state.hostWorld->bodyWanted(peer.id, field.terrain().mapId())) {
    if (field.actors().guests().player(peer.id) && !play.battleScreen().active()) {
      play.scene().parts().coop.coopBodies.removeCoopPlayer(peer.id);
    }
    return false;
  }
  const bool partnerMissing =
      !peer.partner.empty() &&
      (!field.actors().guests().partner(peer.id) ||
       play.scene().parts().coop.coopBodies.coopPartnerSpecies(peer.id) != peer.partner);
  if (field.actors().guests().player(peer.id) && !partnerMissing) {
    return false;
  }
  if (auto added = play.scene().parts().coop.coopBodies.addCoopGuest(peer.id, peer.partner);
      !added) {
    core::logError("coop: could not add player {} to the field: {}", peer.id,
                   added.error().message);
    peer.attachFailed = &play;
  }
  return true;
}

std::string CoopPeerSync::ownName(PlaySession* play) const {
  const OnlineProfile& profile = ctx_.online.profile();
  return coopPlayerName({.profile = profile.name(),
                         .profileNamed = profile.named(),
                         .chosen = play != nullptr && play->coopGame()
                                       ? playerDisplayName(&play->gameSession())
                                       : std::string{},
                         .recent = {}});
}

void CoopPeerSync::shareName(PlaySession* play, const Guests& guestsIn) {
  if (ctx_.online.profile().named() || play == nullptr || !play->coopGame() ||
      !ctx_.lobby.connection().connected()) {
    return;
  }
  const std::string name = ownName(play);
  if (name.empty() || name == ctx_.state.nameSent) {
    return;
  }
  const auto tell = [&](game::coop::CoopLink* link, game::coop::PlayerId self) {
    return link != nullptr &&
           link->send(game::coop::Message{game::coop::PlayerName{.player = self, .name = name}})
               .has_value();
  };
  bool told = false;
  if (ctx_.lobby.isHost()) {
    for (const CoopConnection::Guest& guest : guestsIn) {
      told = tell(guest.link, game::coop::HostPlayerId) || told;
    }
  } else if (game::coop::CoopLink* link = ctx_.lobby.connection().link()) {
    told = tell(link, link->localPlayer());
  }
  if (told) {
    ctx_.state.nameSent = name;
  }
}

void CoopPeerSync::refreshNames(const Guests& guestsIn) {
  for (CoopPeer& peer : ctx_.state.peers) {
    std::string name;
    if (ctx_.lobby.isHost()) {
      const auto guest = std::ranges::find(guestsIn, peer.id, &CoopConnection::Guest::id);
      name = guest != guestsIn.end() ? guest->link->remoteName() : std::string{};
    } else {
      name = ctx_.lobby.connection().seating().remoteName();
    }
    if (name.empty() || name == peer.name) {
      continue;
    }
    peer.name = name;
    peer.label = ctx_.lobby.isHost() ? coopPlayerLabel(peer.id, name) : coopPeerLabel(false, name);
    if (ctx_.state.hostWorld) {
      ctx_.state.hostWorld->rename(peer.id, name);
    }
  }
}

void CoopPeerSync::poll(PlaySession* play) {
  ctx_.state.now = net::Millis{static_cast<std::int64_t>(ctx_.platform.nowSeconds() * 1000.0)};
  for (CoopPeer& peer : ctx_.state.peers) {
    peer.bridge->poll(ctx_.state.now);
    // Before the world's: a partner's new species is known when its form comes.
    for (const game::coop::Message& message :
         peer.bridge->drain(game::coop::MessageFeature::Species)) {
      ctx_.lobby.species().receive(peer.id, message);
    }
    for (const game::coop::Message& message :
         peer.bridge->drain(game::coop::MessageFeature::World)) {
      if (ctx_.state.hostWorld) {
        ctx_.state.hostWorld->receive(peer.id, message, ctx_.state.now);
      } else if (ctx_.state.guestWorld) {
        ctx_.state.guestWorld->receive(message);
      }
    }
  }
  ctx_.lobby.species().flush();
  // A guest whose host went quiet (a long load there) says it waits for it, not a frozen
  // screen.
  if (play != nullptr && !ctx_.lobby.isHost() && !ctx_.state.peers.empty() &&
      ctx_.state.hostWait.due(
          ctx_.state.peers.front().bridge->hostView().worldQuietFor(ctx_.state.now),
          ctx_.state.now)) {
    ctx_.hud.notice(CoopWaitingHostText, ctx_.state.peers.front().label);
  }
  if (play != nullptr && ctx_.state.fieldNotice && !play->fadeProtected()) {
    ctx_.hud.noticeNext(ctx_.state.fieldNotice->key, ctx_.state.fieldNotice->peer,
                        CoopFieldNoticeSeconds);
    ctx_.state.fieldNotice.reset();
  }
  if (play != nullptr && ctx_.state.guestHome.active() &&
      ctx_.platform.nowSeconds() >= ctx_.state.guestHomeCheckAt) {
    ctx_.state.guestHomeCheckAt = ctx_.platform.nowSeconds() + 1.0;
    bringGuestHome(ctx_, *play, false);
  }
}

} // namespace dwe::app
