#pragma once

#include "coop/CoopFeature.hpp"
#include "coop/battles/CoopBattlesGateway.hpp"
#include "core/settings/UserConfig.hpp"
#include "flow/PlayFlow.hpp"
#include "net/CoopState.hpp"
#include "online/rooms/OnlineRooms.hpp"
#include "player_registry.hpp"

namespace dwe::modules {
class EventBus;
} // namespace dwe::modules

namespace dwe::platform {
class Platform;
} // namespace dwe::platform

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::app {

// What the co-op game's parts share: the run's services, the feature's pieces and its state.
struct CoopContext {
  const platform::Platform& platform;
  const assets::VirtualFileSystem& files;
  const Options& options;
  UserConfig& config;
  ui::Ui& ui;
  PlayFlow& flow;
  PlayerRegistry& players;
  CoopScreen& lobby;
  OnlineRooms& online;
  CoopHud& hud;
  CoopWhereabouts& whereabouts;
  CoopBattlesGateway& battles;
  CoopLeadBattles& leadBattles;
  CoopTrades& trades;
  CoopDuels& duels;
  CoopTraining& training;
  CoopEvents& events;
  CoopSync& sync;
  // CoopFeature::bus: the lobby's and the battles' events.
  modules::EventBus& bus;
  CoopState& state;
};

// The bridge of what is shared with one other player at a time (the battles, #363): the host's
// first guest's (the lowest id), or a guest's to the host.
[[nodiscard]] CoopGameplayBridge* bridgeOf(const CoopState& state);
// The other players' links: every guest's on the host, the host's on a guest.
[[nodiscard]] CoopPeerSet peerSetOf(const CoopState& state);
// The same links as the co-op battles take them.
[[nodiscard]] std::vector<CoopBattlePeer> battlePeersOf(const CoopState& state);
// How a player of the session is named (the trades' document and notices): a player of a link
// as its tag names it, any other by its name in the session, else "Guest {number}".
[[nodiscard]] CoopPeerLabel namedLabelOf(const CoopContext& context, game::coop::PlayerId id);
[[nodiscard]] CoopPeerLabel labelOf(const CoopContext& context, game::coop::PlayerId id);
// A guest's partner and bag go home to its own save (coop_guest_return.hpp): now and then while it
// plays, and when its game ends.
void bringGuestHome(const CoopContext& context, PlaySession& play, bool ending);

} // namespace dwe::app
