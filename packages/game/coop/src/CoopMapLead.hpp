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

// Where a guest stands for the free roam bookkeeping, and whether its partner fights (#450).
struct MapPresence {
  PlayerId id = GuestPlayerId;
  std::string mapId;
  bool fighting = false;
};

// Free roam (#450, coop-free-roam.md §9): the lead of each map the host is not on, the guest whose
// game simulates its NPCs and ground for the others there. The first guest to arrive leads; when it
// leaves the map or goes quiet, the next one by arrival takes over. The host's map has none.
class MapLeads {
public:
  // `guests`: the guests heard lately and where each stands, in id order. True when a lead changed.
  bool update(std::span<const MapPresence> guests, std::string_view hostMap);
  [[nodiscard]] std::optional<PlayerId> leadOf(std::string_view mapId) const;
  [[nodiscard]] bool leads(PlayerId id) const;
  // The maps that have a lead.
  [[nodiscard]] std::vector<std::string> maps() const;

private:
  struct Arrival {
    PlayerId id = GuestPlayerId;
    std::string mapId;
  };
  // Every present guest, in the order it came to its map.
  std::vector<Arrival> arrivals_;
  std::string hostMap_;
};

// The wild enemies a guest fights on its own on a host-less map (#450): while one fights them, no
// other player there starts a battle with them. An engagement ends when its player stops fighting
// after it was seen fighting, leaves the map or never shows a fight within EngageGrace.
class NpcEngagements {
public:
  static constexpr net::Millis EngageGrace{5000};

  // Whether a player other than `by` fights one of `slots` on `mapId`.
  [[nodiscard]] bool taken(PlayerId by, std::string_view mapId,
                           std::span<const std::int16_t> slots) const;
  // Replaces `by`'s engagement; its grace runs from the next update.
  void engage(PlayerId by, std::string mapId, std::vector<std::int16_t> slots);
  // Each tick, with every guest and where it stands.
  void update(std::span<const MapPresence> guests, net::Millis now);
  void leave(PlayerId id);
  [[nodiscard]] std::size_t size() const { return engagements_.size(); }
  // The enemies the players fight on their own on `mapId`.
  [[nodiscard]] std::vector<std::size_t> slotsOn(std::string_view mapId) const;

private:
  struct Engagement {
    PlayerId by = GuestPlayerId;
    std::string mapId;
    std::vector<std::int16_t> slots;
    std::optional<net::Millis> since;
    bool seenFighting = false;
  };
  std::vector<Engagement> engagements_;
};

} // namespace dwe::game::coop
