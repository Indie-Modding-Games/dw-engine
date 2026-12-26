#pragma once

#include <CoopProtocol.hpp>
#include <PeerLink.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::coop {

// Where a player stands: the map, the position in integral world units, the yaw in 1/65536 of a
// turn and how it moves. The same quantization as the wire, so the host keeps exactly what it
// sends and compares like with like.
struct PlayerPose {
  std::string mapId;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;
  std::uint16_t yaw = 0;
  Motion motion = Motion::Idle;
  // The sender's teleport count (EntityState::teleports): a change is a jump, however slow.
  std::uint8_t teleports = 0;

  friend bool operator==(const PlayerPose&, const PlayerPose&) = default;
};

// The pose a player's state message carries.
PlayerPose poseOf(const PlayerState& state);

// One player of the session, as the authority keeps it (#354, #355).
struct PlayerRecord {
  PlayerId id = HostPlayerId;
  std::string name;
  std::string partnerSpecies;
  // Bumped each time the host puts the player somewhere itself (join, map change, refused state).
  std::uint16_t epoch = 0;
  // The newest state taken from the player's owner, if any since the last epoch.
  std::optional<std::uint32_t> sequence;
  // The newest valid pose: the owner's newest valid state, or where the host put it.
  std::optional<PlayerPose> pose;
  // The figure its owner's newest valid state has it on (PlayerState::riding).
  std::optional<std::int32_t> riding;
  // When the owner was last heard from, and when its newest state was taken.
  net::Millis heardAt{0};
  net::Millis acceptedAt{0};
  // States refused since the newest one taken: past a few, the host corrects the player.
  std::uint32_t refusedInRow = 0;
  // Its partner fights (the roster tells everyone, #450).
  bool fighting = false;
  // It leads its host-less map: its game simulates the NPCs and ground there (#450).
  bool lead = false;
};

// Who is in the session (#355): the host and the guests by id, each with its name, partner and
// newest pose, and the roster's revision that moves on with every change the roster shows.
class PlayerRegistry {
public:
  PlayerRegistry(std::string hostName, std::string hostPartner);

  // A joining guest takes the lowest free id (none when the session is full): a guest that comes
  // back after it left joins again as a new record, with a fresh epoch and sequence, so nothing of
  // its old link can write into the new one. `as`: the id its link already gave it (the host's
  // welcome, #352); none when that id is taken or not a guest's.
  [[nodiscard]] std::optional<PlayerId> join(std::string name, std::string partnerSpecies,
                                             net::Millis now, std::optional<PlayerId> as = {});
  // Removes a guest (left, dropped or timed out); false when it was not there. The host stays.
  bool leave(PlayerId id);
  void setPartner(PlayerId id, std::string partnerSpecies);
  // A name told after the player joined (PlayerName): the roster shows it with the next change.
  void rename(PlayerId id, std::string name);
  void setFighting(PlayerId id, bool fighting);
  void setLead(PlayerId id, bool lead);
  [[nodiscard]] const PlayerRecord* find(PlayerId id) const;
  [[nodiscard]] std::span<const PlayerRecord> players() const { return players_; }
  [[nodiscard]] std::size_t size() const { return players_.size(); }
  [[nodiscard]] bool full() const { return players_.size() >= MaxPlayers; }
  // Changes on every join, leave, partner change, map change, fight or lead change: the roster to
  // send when it moved on.
  [[nodiscard]] std::uint32_t revision() const { return revision_; }
  [[nodiscard]] Roster roster() const;
  // Presence (for what is shared per map, such as battles): the players whose newest valid pose is
  // on `mapId`, the host included, by id.
  [[nodiscard]] std::vector<PlayerId> playersOn(std::string_view mapId) const;
  // Guests not heard from for `limit` (their link died without a word).
  [[nodiscard]] std::vector<PlayerId> silent(net::Millis now, net::Millis limit) const;
  void heard(PlayerId id, net::Millis now);

protected:
  [[nodiscard]] PlayerRecord* record(PlayerId id);
  // A change the roster shows: a player's map among them.
  void touch() { ++revision_; }

private:
  std::vector<PlayerRecord> players_;
  std::uint32_t revision_ = 1;
};

} // namespace dwe::game::coop
