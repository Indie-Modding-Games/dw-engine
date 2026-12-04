#pragma once

#include <CoopProtocol.hpp>

#include <vector>

namespace dwe::app {

class CoopBattleLink;
class CoopGameplayBridge;

// The other side of one link of a co-op game: each guest's on the host (or on the game that runs
// the battles), the host's on a guest. Every part that talks to the others takes them as a PeerSet.
template <class Link>
struct CoopPeerOf {
  game::coop::PlayerId id = game::coop::HostPlayerId;
  Link* bridge = nullptr;
};

using CoopBridgePeer = CoopPeerOf<CoopGameplayBridge>;
// The battles' peers: a link's bridge, or a map lead's battles relayed by the host.
using CoopBattlePeer = CoopPeerOf<CoopBattleLink>;
using CoopPeerSet = std::vector<CoopBridgePeer>;

} // namespace dwe::app
