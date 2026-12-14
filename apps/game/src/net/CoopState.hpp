#pragma once

#include <NetSignal.hpp>
#include <SaveFile.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/hud/CoopHud.hpp"
#include "coop/lobby/CoopCommands.hpp"
#include "coop/lobby/CoopGuestReturn.hpp"
#include "coop/world/CoopWorld.hpp"

namespace dwe::app {

class PlaySession;

// One of the co-op game's gameplay bridges, one per other player (#352): on the host one per
// guest in play, by id; on a guest the one to the host. Each borrows its connection link (by
// generation).
struct CoopPeer {
  game::coop::PlayerId id = game::coop::HostPlayerId;
  std::uint64_t link = 0;
  std::string name;
  std::string partner;
  // The host's: the registry's controller of this guest. A guest's: its own, of the host's.
  NetworkFieldController* controller = nullptr;
  std::unique_ptr<NetworkFieldController> ownController;
  std::unique_ptr<CoopGameplayBridge> bridge;
  // How the tag and the notices name this player.
  CoopPeerLabel label;
  // The game whose field refused this guest, so it is not tried again every frame.
  const PlaySession* attachFailed = nullptr;
};

// A notice the field shows once its fade is over.
struct FieldNotice {
  std::string_view key;
  CoopPeerLabel peer;
};

// The co-op game's state between frames: the bridges, the shared world and what waits to be said.
struct CoopState {
  std::vector<CoopPeer> peers;
  // A guest's notice while its host is busy with a long load (the links stay alive meanwhile).
  CoopHostWait hostWait;
  std::uint32_t worldTick = 0;
  // The co-op game's shared world (coop_world.hpp): the host's authority over the session, or a
  // guest's side of it. Both go with the bridge.
  std::optional<CoopHostWorld> hostWorld;
  // Free roam (#450): the held seats' places while no guest is in (the world goes with the last).
  std::map<game::coop::PlayerId, game::coop::PlayerPose> seatsKept;
  std::optional<CoopGuestWorld> guestWorld;
  // Players that left while a battle ran: their bodies go once it ends.
  std::set<game::field::PlayerId> leftBodies;
  bool sleepWaitShown = false;
  // The host's room went while the guest played: its game ends after this frame's ticks.
  bool hostLeft = false;
  CoopGuestHome guestHome;
  std::optional<game::save::SaveFile> guestSafeSave;
  double guestHomeCheckAt = 0.0;
  std::optional<FieldNotice> fieldNotice;
  // The console's coop_fell: a player that falls on the next tick (a developer tool).
  std::optional<game::coop::PlayerId> fell;
  // The name this player told the others after its game began (#499); empty while none was.
  std::string nameSent;
  // This tick's time on the links.
  net::Millis now{0};
};

} // namespace dwe::app
