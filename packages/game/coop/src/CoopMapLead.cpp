#include <CoopMapLead.hpp>

#include <algorithm>
#include <utility>

namespace dwe::game::coop {

bool MapLeads::update(std::span<const MapPresence> guests, std::string_view hostMap) {
  std::vector<std::pair<std::string, PlayerId>> before;
  for (const std::string& map : maps()) {
    before.emplace_back(map, *leadOf(map));
  }
  std::erase_if(arrivals_, [&](const Arrival& arrival) {
    const auto guest = std::ranges::find(guests, arrival.id, &MapPresence::id);
    return guest == guests.end() || guest->mapId != arrival.mapId;
  });
  for (const MapPresence& guest : guests) {
    if (!guest.mapId.empty() && !std::ranges::contains(arrivals_, guest.id, &Arrival::id)) {
      arrivals_.push_back({.id = guest.id, .mapId = guest.mapId});
    }
  }
  hostMap_ = hostMap;
  std::vector<std::pair<std::string, PlayerId>> after;
  for (const std::string& map : maps()) {
    after.emplace_back(map, *leadOf(map));
  }
  return before != after;
}

std::optional<PlayerId> MapLeads::leadOf(std::string_view mapId) const {
  if (mapId.empty() || mapId == hostMap_) {
    return std::nullopt;
  }
  const auto first = std::ranges::find(arrivals_, mapId, &Arrival::mapId);
  if (first == arrivals_.end()) {
    return std::nullopt;
  }
  return first->id;
}

bool MapLeads::leads(PlayerId id) const {
  const auto arrival = std::ranges::find(arrivals_, id, &Arrival::id);
  return arrival != arrivals_.end() && leadOf(arrival->mapId) == id;
}

std::vector<std::string> MapLeads::maps() const {
  std::vector<std::string> maps;
  for (const Arrival& arrival : arrivals_) {
    if (arrival.mapId != hostMap_ && !std::ranges::contains(maps, arrival.mapId)) {
      maps.push_back(arrival.mapId);
    }
  }
  std::ranges::sort(maps);
  return maps;
}

bool NpcEngagements::taken(PlayerId by, std::string_view mapId,
                           std::span<const std::int16_t> slots) const {
  return std::ranges::any_of(engagements_, [&](const Engagement& engagement) {
    return engagement.by != by && engagement.mapId == mapId &&
           std::ranges::any_of(slots, [&](std::int16_t slot) {
             return std::ranges::contains(engagement.slots, slot);
           });
  });
}

void NpcEngagements::engage(PlayerId by, std::string mapId, std::vector<std::int16_t> slots) {
  leave(by);
  engagements_.push_back(
      {.by = by, .mapId = std::move(mapId), .slots = std::move(slots), .since = std::nullopt});
}

void NpcEngagements::update(std::span<const MapPresence> guests, net::Millis now) {
  std::erase_if(engagements_, [&](Engagement& engagement) {
    const auto guest = std::ranges::find(guests, engagement.by, &MapPresence::id);
    if (guest == guests.end() || guest->mapId != engagement.mapId) {
      return true;
    }
    if (!engagement.since) {
      engagement.since = now;
    }
    if (guest->fighting) {
      engagement.seenFighting = true;
      return false;
    }
    return engagement.seenFighting || now - *engagement.since > EngageGrace;
  });
}

std::vector<std::size_t> NpcEngagements::slotsOn(std::string_view mapId) const {
  std::vector<std::size_t> slots;
  for (const Engagement& engagement : engagements_) {
    if (engagement.mapId != mapId) {
      continue;
    }
    for (const std::int16_t slot : engagement.slots) {
      if (slot >= 0) {
        slots.push_back(static_cast<std::size_t>(slot));
      }
    }
  }
  return slots;
}

void NpcEngagements::leave(PlayerId id) {
  std::erase_if(engagements_, [id](const Engagement& engagement) { return engagement.by == id; });
}

} // namespace dwe::game::coop
