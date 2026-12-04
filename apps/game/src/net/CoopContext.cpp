#include "net/CoopContext.hpp"

#include <dwe/core/log.hpp>

#include <chrono>

#include "coop/battles/CoopBattlesGateway.hpp"
#include "coop/lobby/CoopScreen.hpp"
#include "coop/trades/CoopTrades.hpp"
#include "play/session/PlaySession.hpp"
#include "session_start.hpp"

namespace dwe::app {

CoopGameplayBridge* bridgeOf(const CoopState& state) {
  return state.peers.empty() ? nullptr : state.peers.front().bridge.get();
}

CoopPeerSet peerSetOf(const CoopState& state) {
  CoopPeerSet peers;
  for (const CoopPeer& peer : state.peers) {
    peers.push_back({.id = peer.id, .bridge = peer.bridge.get()});
  }
  return peers;
}

std::vector<CoopBattlePeer> battlePeersOf(const CoopState& state) {
  std::vector<CoopBattlePeer> peers;
  for (const CoopPeer& peer : state.peers) {
    peers.push_back({.id = peer.id, .bridge = peer.bridge.get()});
  }
  return peers;
}

CoopPeerLabel namedLabelOf(const CoopContext& context, game::coop::PlayerId id) {
  if (context.lobby.isHost()) {
    const auto peer = std::ranges::find(context.state.peers, id, &CoopPeer::id);
    if (peer != context.state.peers.end()) {
      return peer->label;
    }
  } else if (id == game::coop::HostPlayerId && !context.state.peers.empty()) {
    return context.state.peers.front().label;
  }
  std::string name;
  if (context.state.hostWorld) {
    for (const game::coop::PlayerRecord& record : context.state.hostWorld->authority().players()) {
      if (record.id == id) {
        name = record.name;
      }
    }
  } else if (context.state.guestWorld && context.state.guestWorld->roster()) {
    for (const game::coop::RosterEntry& entry : context.state.guestWorld->roster()->players) {
      if (entry.id == id) {
        name = entry.name;
      }
    }
  }
  return coopPlayerLabel(id, name);
}

CoopPeerLabel labelOf(const CoopContext& context, game::coop::PlayerId id) {
  std::vector<std::string> names;
  if (context.state.hostWorld) {
    for (const game::coop::PlayerRecord& record : context.state.hostWorld->authority().players()) {
      names.push_back(record.name);
    }
  } else if (context.state.guestWorld && context.state.guestWorld->roster()) {
    for (const game::coop::RosterEntry& entry : context.state.guestWorld->roster()->players) {
      names.push_back(entry.name);
    }
  }
  return distinctPeerLabel(namedLabelOf(context, id), id, names);
}

void bringGuestHome(const CoopContext& context, PlaySession& play, bool ending) {
  if (!play.coopGuest() || !context.state.guestHome.active()) {
    return;
  }
  // A trade under way may still swap or swap back: its bag is not safe to take until it closes.
  const bool trading = context.trades.party() && (context.trades.party()->state().has_value() ||
                                                  context.trades.party()->holdsBag());
  if (!trading) {
    if (auto now = play.coopGuestSave()) {
      context.state.guestSafeSave = std::move(*now);
    }
  }
  const double seconds = context.platform.nowSeconds();
  if (context.state.guestSafeSave &&
      (ending ? context.state.guestHome.changed(*context.state.guestSafeSave)
              : context.state.guestHome.due(*context.state.guestSafeSave, seconds))) {
    auto storage = saveStorageFor(context.options, true);
    auto settings = game::save::loadSaveSettings(context.files);
    core::Result<std::string> written = core::fail("save storage is not available");
    if (storage != nullptr && !settings) {
      written = std::unexpected{settings.error()};
    } else if (storage != nullptr) {
      written = context.state.guestHome.bringHome(
          *storage, *settings, *context.state.guestSafeSave,
          std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()), seconds);
    }
    if (written) {
      context.lobby.guest().keepBrought(std::move(*written));
      if (ending) {
        context.hud.noticeNext(CoopWentHomeText,
                               coopPeerLabel(false, context.state.guestHome.host()));
      }
    } else {
      context.state.guestHome.failed(seconds);
      core::logWarning("coop: the partner and the bag could not go home: {}",
                       written.error().message);
      if (ending) {
        context.hud.noticeNext(CoopHomeFailedText);
      }
    }
  }
  if (ending) {
    context.state.guestHome.end();
    context.state.guestSafeSave.reset();
  }
}

} // namespace dwe::app
