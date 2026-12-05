#pragma once

#include <CoopProtocol.hpp>
#include <PeerLink.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace dwe::game::coop {

struct SyncRules {
  // How far (world units) a guest may hold a player from where the host has it: the snapshots play
  // a little behind, so a running player is a few hundred units off without anything wrong.
  float tolerance = 600.0F;
  // A divergence that lasts this long is persistent: something is out of sync, not just late.
  net::Millis persistAfter{2000};
};

// One player a guest holds away from the host's authority: on another map (distance < 0), or
// farther than the tolerance.
struct SyncDivergence {
  PlayerId guest = GuestPlayerId;
  PlayerId player = HostPlayerId;
  std::string heldMap;
  std::string authorityMap;
  float distance = -1.0F;
  net::Millis since{0};
  bool persistent = false;

  friend bool operator==(const SyncDivergence&, const SyncDivergence&) = default;
};

// "map (x, y, z)" for the monitor's lines and events.
[[nodiscard]] std::string syncPlaceText(const std::string& mapId, std::int32_t x, std::int32_t y,
                                        std::int32_t z);

// The players each guest holds away from where the host has them, and since when: one that stays
// off past SyncRules::persistAfter is persistent.
class SyncDivergences {
public:
  explicit SyncDivergences(SyncRules rules) : rules_{rules} {}

  // A guest's newest report against the host's places: the events it brings (a divergence turned
  // persistent, one back in sync).
  [[nodiscard]] std::vector<std::string> judge(PlayerId guest, const SyncReport& report,
                                               std::span<const SyncHeld> authority,
                                               net::Millis now);
  void forget(PlayerId guest);
  [[nodiscard]] std::vector<SyncDivergence> list() const;
  [[nodiscard]] bool empty() const { return open_.empty(); }
  [[nodiscard]] const SyncDivergence* find(PlayerId guest, PlayerId player) const;

private:
  using Key = std::pair<PlayerId, PlayerId>;
  void settle(const Key& key, std::optional<SyncDivergence> found, const SyncHeld& held,
              net::Millis now, std::vector<std::string>& events);

  SyncRules rules_;
  std::map<Key, SyncDivergence> open_;
};

} // namespace dwe::game::coop
