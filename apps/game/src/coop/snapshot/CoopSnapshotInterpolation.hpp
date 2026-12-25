#pragma once

#include <CoopAuthority.hpp>
#include <CoopProtocol.hpp>
#include <PeerLink.hpp>

#include <glm/glm.hpp>

#include <map>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::app {

struct PresentedCoopEntity {
  std::uint16_t networkId = 0;
  game::coop::PlayerId owner = game::coop::HostPlayerId;
  game::coop::EntityRole role = game::coop::EntityRole::Npc;
  glm::vec3 position{};
  float yaw = 0.0F;
  game::coop::Motion motion = game::coop::Motion::Idle;
  std::optional<game::coop::ActionClip> action = std::nullopt;
  std::uint8_t teleports = 0;
};

struct PresentedCoopWorld {
  std::string mapId;
  std::uint32_t worldTick = 0;
  std::uint32_t acknowledgedCommand = 0;
  std::vector<PresentedCoopEntity> entities;
  // Snapshot::npcsWhole.
  bool npcsWhole = false;
  // Who rides the map's figures, as the newest word has it.
  std::vector<game::coop::FigureSeat> riders;
};

// The host's snapshots as a guest draws them (#354): every entity on a track of its own
// (game::coop::PoseTrack) played a little behind the newest snapshot on the guest's clock, so the
// motion is smooth whatever the network's jitter and the local frame rate. A late snapshot only
// fills the tracks it still reaches in time; a map change starts every track over.
class CoopSnapshotInterpolation {
public:
  // The host stamps a snapshot every SnapshotTicks of its 60 Hz field: its world tick times this
  // is the host's clock the tracks play by.
  static constexpr net::Millis SnapshotPeriod{50};

  // False for one not newer than the newest kept; a late one of the same map still fills tracks.
  [[nodiscard]] bool push(game::coop::Snapshot snapshot, net::Millis now);
  // The entities of the newest snapshot, each where its track draws it at `now`.
  [[nodiscard]] std::optional<PresentedCoopWorld> sample(net::Millis now) const;
  // Presence as the guest knows it: the players the newest snapshot shows on `mapId` (the host's
  // map; none on any other), by id.
  [[nodiscard]] std::vector<game::coop::PlayerId> playersOn(std::string_view mapId) const;
  void reset();

private:
  std::optional<game::coop::Snapshot> latest_;
  std::map<std::uint16_t, game::coop::PoseTrack> tracks_;
};

} // namespace dwe::app
