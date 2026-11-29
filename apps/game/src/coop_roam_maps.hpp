#pragma once

#include <dwe/game/coop/map_lead.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/net/peer_link.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

struct CoopOutgoing;

// The host's share of the maps it is not on, in free roam (#450, coop-free-roam.md §9): who leads
// each one, the lead's NPCs relayed to the others there, the NPCs a battle there took off, the
// lead's ground (claimed through the host, one taker per item) and the wild enemies a guest fights
// on its own there.
class CoopRoamMaps {
public:
  struct Guest {
    game::coop::PlayerId id = game::coop::GuestPlayerId;
    std::string mapId;
    bool fighting = false;
    // Not quiet long enough to lose a lead (CoopHostWorld::LeadQuiet).
    bool heard = true;
  };

  // The guests and the host's map now; true when a lead changed.
  bool update(std::span<const Guest> guests, std::string_view hostMap, net::Millis now);
  [[nodiscard]] bool leads(game::coop::PlayerId id) const { return leads_.leads(id); }
  [[nodiscard]] std::optional<game::coop::PlayerId> leadOf(std::string_view mapId) const {
    return leads_.leadOf(mapId);
  }
  // A guest's LeadNpcs, GroundItems or NpcsGone; `from` stands on `fromMap`. The rest is ignored.
  void receive(game::coop::PlayerId from, std::string_view fromMap,
               const game::coop::Message& message, net::Millis now);
  // What the host takes over when it comes to a map a guest led: the lead's newest NPCs (sent
  // within HandOverAge) and the NPCs a battle there took off; none without them.
  static constexpr net::Millis HandOverAge{5000};
  struct HandOver {
    std::vector<game::coop::EntityState> npcs;
    std::vector<std::int16_t> gone;
  };
  [[nodiscard]] std::optional<HandOver> handOver(std::string_view mapId, net::Millis now) const;
  // The lead's NPCs for the others on its map, newest only (sent at the snapshots' pace).
  [[nodiscard]] std::vector<CoopOutgoing> takeNpcRelays();
  // The NPCs gone and the ground for the others on each map, and what a guest that came to a
  // host-less map needs there.
  void share(std::vector<CoopOutgoing>& out);
  // A guest's claim on the ground of a map with a lead: granted when the lead's list still holds
  // that item; the lead is told to take it off.
  [[nodiscard]] bool grant(game::coop::PlayerId from, const game::coop::ItemClaim& claim,
                           std::vector<CoopOutgoing>& out);
  void leave(game::coop::PlayerId id);
  [[nodiscard]] game::coop::NpcEngagements& engagements() { return engagements_; }
  // The lead's ground of a map as the host keeps it (none before the lead sent it).
  [[nodiscard]] const game::coop::GroundItems* groundOf(std::string_view mapId) const;

private:
  [[nodiscard]] std::vector<game::coop::PlayerId> othersOn(std::string_view mapId,
                                                           game::coop::PlayerId but) const;
  void sendGround(std::string_view mapId, std::vector<CoopOutgoing>& out) const;

  game::coop::MapLeads leads_;
  game::coop::NpcEngagements engagements_;
  std::vector<Guest> guests_;
  std::string hostMap_;
  std::map<game::coop::PlayerId, game::coop::LeadNpcs> npcRelays_;
  std::map<std::string, std::set<std::int16_t>, std::less<>> gone_;
  struct LeadSeen {
    game::coop::LeadNpcs npcs;
    net::Millis at{0};
  };
  std::map<std::string, LeadSeen, std::less<>> leadSeen_;
  std::vector<std::pair<game::coop::PlayerId, game::coop::NpcsGone>> goneNews_;
  struct LeadGround {
    game::coop::PlayerId lead = game::coop::GuestPlayerId;
    game::coop::GroundItems list;
  };
  std::map<std::string, LeadGround, std::less<>> ground_;
  std::set<std::string, std::less<>> groundNews_;
  std::map<game::coop::PlayerId, std::string> arrivedOn_;
};

} // namespace dwe::app
