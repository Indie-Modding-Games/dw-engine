#include "net/CoopPresent.hpp"

#include <CoreLog.hpp>
#include <FieldParts.hpp>

#include <algorithm>
#include <functional>

#include "coop/battles/CoopBattlesGateway.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "coop/roam/CoopRoam.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "coop/training/CoopTraining.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

void CoopPresent::beforeUpdate(PlaySession* play) {
  if (!ctx_.state.peers.empty() && ctx_.lobby.connection().connected() && ctx_.state.guestWorld) {
    const net::Millis drawnAt{static_cast<std::int64_t>(ctx_.platform.nowSeconds() * 1000.0)};
    auto presented = bridgeOf(ctx_.state)->hostView().presentedWorld(drawnAt);
    // A duel this guest does not watch takes both partners into the host's battle.
    if (const auto hidden = ctx_.battles.guest().hiddenPartners(); presented && !hidden.empty()) {
      std::erase_if(presented->entities, [&](const PresentedCoopEntity& entity) {
        return entity.role == game::coop::EntityRole::Partner &&
               std::ranges::contains(hidden, entity.owner);
      });
    }
    // Free roam: on a map the host is not on, the others there as the host relays them.
    std::optional<PresentedCoopWorld> mapPlayers;
    if (const std::string& here = play->scene().field().terrain().mapId();
        (!presented || presented->mapId != here) &&
        bridgeOf(ctx_.state)->hostView().mapPlayersMap() == here) {
      mapPlayers = bridgeOf(ctx_.state)->hostView().presentedMapPlayers(drawnAt);
    }
    const PresentedCoopWorld* shown = mapPlayers ? &*mapPlayers : presented ? &*presented : nullptr;
    presentCoopPlayers(play->scene(), shown, *ctx_.state.guestWorld,
                       ctx_.lobby.guest().remotePartnerSpecies(), ctx_.battles.guest().fighting());
    // On a map the host is not on, the NPCs as the map's lead simulates them (none for the
    // lead itself: they are its own).
    std::optional<PresentedCoopWorld> leadNpcs;
    if (const std::string& here = play->scene().field().terrain().mapId();
        (!presented || presented->mapId != here) && !ctx_.state.guestWorld->session().leads(here)) {
      leadNpcs = bridgeOf(ctx_.state)->hostView().presentedLeadNpcs(drawnAt);
    }
    play->mirrorCoopNpcs(leadNpcs ? &*leadNpcs : presented ? &*presented : nullptr, drawnAt);
  } else {
    play->mirrorCoopNpcs(nullptr, {});
  }
}

void CoopPresent::afterUpdate(PlaySession* play) {
  showTags(play);
  showAway(play);
  ctx_.hud.hold(play->localMenusOpen());
}

void CoopPresent::noGame() {
  ctx_.hud.showTag({});
  ctx_.hud.showAway({});
  ctx_.hud.hold(false);
}

// A tag over each other player: the host's guests; on a guest the host and the other guests of
// its roster (#352).
std::vector<std::pair<game::coop::PlayerId, CoopPeerLabel>> CoopPresent::others() const {
  std::vector<std::pair<game::coop::PlayerId, CoopPeerLabel>> coopOthers;
  if (ctx_.lobby.isHost()) {
    for (const CoopPeer& peer : ctx_.state.peers) {
      coopOthers.emplace_back(peer.id, peer.label);
    }
    return coopOthers;
  }
  if (ctx_.state.peers.empty()) {
    return coopOthers;
  }
  coopOthers.emplace_back(game::coop::HostPlayerId, ctx_.state.peers.front().label);
  if (!ctx_.state.guestWorld || !ctx_.state.guestWorld->roster()) {
    return coopOthers;
  }
  for (const game::coop::RosterEntry& entry : ctx_.state.guestWorld->roster()->players) {
    if (entry.id != game::coop::HostPlayerId && entry.id != ctx_.state.guestWorld->self()) {
      coopOthers.emplace_back(entry.id, coopPlayerLabel(entry.id, entry.name));
    }
  }
  return coopOthers;
}

void CoopPresent::showTags(PlaySession* play) {
  const auto coopOthers = others();
  std::vector<CoopTagView> coopTags;
  for (const auto& [id, label] : coopOthers) {
    const std::optional<glm::vec2> head = play->scene().parts().coop.coopViews.coopHeadInWindow(id);
    coopTags.push_back(coopTagViewOf(
        label,
        head ? std::optional{screens::WindowFraction{.x = head->x, .y = head->y}} : std::nullopt,
        play->fieldRunning() && !play->localMenusOpen(),
        ctx_.trades.askNearest(*play, id) && !ctx_.training.training(id),
        ctx_.training.training(id)));
  }
  ctx_.hud.showTags(coopTags);
}

namespace {

std::string partnerOf(const game::coop::Roster& roster, game::coop::PlayerId id) {
  const auto entry = std::ranges::find(roster.players, id, &game::coop::RosterEntry::id);
  return entry != roster.players.end() ? entry->partnerSpecies : std::string{};
}

} // namespace

void CoopPresent::showAway(PlaySession* play) {
  std::vector<CoopAwayView> coopAway;
  std::vector<WorldMapPlayer> coopOnMap;
  const bool coopFreeRoam =
      ctx_.state.hostWorld
          ? ctx_.state.hostWorld->roam() == game::coop::CoopRoam::Free
          : ctx_.state.guestWorld && ctx_.lobby.options().coopRoam() == game::coop::CoopRoam::Free;
  std::optional<game::coop::Roster> coopRoster;
  // A guest goes into a group map only with the host there; the host goes anywhere.
  std::function<bool(std::string_view)> coopGroupMapOf;
  if (coopFreeRoam && !ctx_.state.peers.empty() && ctx_.lobby.connection().connected()) {
    std::vector<CoopWhere> others;
    if (ctx_.state.hostWorld) {
      coopRoster = ctx_.state.hostWorld->authority().roster();
      others = coopWhereOf(*coopRoster, game::coop::HostPlayerId);
    } else if (ctx_.state.guestWorld->roster()) {
      coopRoster = *ctx_.state.guestWorld->roster();
      others = coopWhereOf(*coopRoster, ctx_.state.guestWorld->self());
      coopGroupMapOf = [play](std::string_view to) { return play->coopGroupMap(to); };
    }
    const std::string& selfMap = play->scene().field().terrain().mapId();
    const bool selfFree =
        !play->battleScreen().active() && !play->scene().field().transition().mapChangePending() &&
        !play->scene().parts().coop.coopViews.movingCoopSelf() && !play->ownDeathHoldsMap();
    for (const CoopZoneNotice& notice :
         ctx_.whereabouts.update(others, selfMap, ctx_.platform.nowSeconds())) {
      ctx_.hud.noticeNext(notice.zoneKey.empty() ? CoopCameHereText : CoopEnteredZoneText,
                          labelOf(ctx_, notice.id), CoopHud::NoticeSeconds, notice.zoneKey);
    }
    if (play->fieldRunning() && !play->localMenusOpen()) {
      for (const CoopElsewhere& away : ctx_.whereabouts.elsewhere(others, selfMap)) {
        coopAway.push_back({.peer = labelOf(ctx_, away.id), .zoneKey = away.zoneKey});
      }
    }
    for (const CoopWhere& where : others) {
      coopOnMap.push_back(
          {.label = labelOf(ctx_, where.id),
           .mapId = where.mapId,
           .fighting = where.fighting,
           .id = where.id,
           .canGo = selfFree && coopTravelOpen(coopGroupMapOf, *coopRoster, where.id, selfMap),
           .partner = play->scene().parts().actors.speciesModels.looks().shownOf(
               partnerOf(*coopRoster, where.id))});
    }
    // «Go to» (#450): the host goes there itself; a guest asks the host, which moves it.
    if (const auto goTo = play->takeCoopGoTo(); goTo && coopRoster) {
      const game::coop::PlayerRecord* target =
          ctx_.state.hostWorld ? ctx_.state.hostWorld->authority().find(*goTo) : nullptr;
      if (!selfFree || !coopTravelOpen(coopGroupMapOf, *coopRoster, *goTo, selfMap) ||
          (ctx_.state.hostWorld && (target == nullptr || !target->pose))) {
        ctx_.hud.notice(CoopGoToClosedText, labelOf(ctx_, *goTo));
      } else if (ctx_.state.hostWorld) {
        core::logInfo("coop: the host goes to player {} on {}", *goTo, target->pose->mapId);
        play->scene().parts().coop.coopViews.moveCoopSelf(target->pose->mapId, std::nullopt,
                                                          coopSpawnOf(*target->pose), false, true);
      } else if (auto sent = ctx_.state.peers.front().bridge->send(
                     game::coop::Message{game::coop::TravelAsk{.to = *goTo}});
                 !sent) {
        core::logWarning("coop: could not ask the host to go to player {}: {}", *goTo,
                         sent.error().message);
      } else if (const auto there =
                     std::ranges::find(coopRoster->players, *goTo, &game::coop::RosterEntry::id);
                 there != coopRoster->players.end()) {
        ctx_.state.guestWorld->askedToGo(there->mapId);
      }
    }
  }
  ctx_.hud.showAway(coopAway);
  play->showCoopOnWorldMap(std::move(coopOnMap));
}

} // namespace dwe::app
