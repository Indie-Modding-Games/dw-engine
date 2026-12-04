#include "coop/roam/CoopRoam.hpp"

#include <algorithm>

namespace dwe::app {

namespace coop = game::coop;

std::vector<CoopWhere> coopWhereOf(const coop::Roster& roster, coop::PlayerId self) {
  std::vector<CoopWhere> where;
  for (const coop::RosterEntry& entry : roster.players) {
    if (entry.id != self) {
      where.push_back({.id = entry.id, .mapId = entry.mapId, .fighting = entry.fighting});
    }
  }
  return where;
}

bool coopMapOpenToGuest(bool groupMap, const coop::Roster* roster, std::string_view to) {
  if (!groupMap) {
    return true;
  }
  return roster != nullptr && std::ranges::any_of(roster->players, [&](const auto& entry) {
           return entry.id == coop::HostPlayerId && entry.mapId == to;
         });
}

bool coopTravelOpen(const std::function<bool(std::string_view)>& groupMap,
                    const coop::Roster& roster, coop::PlayerId to, std::string_view selfMap) {
  const auto target = std::ranges::find(roster.players, to, &coop::RosterEntry::id);
  return target != roster.players.end() && !target->mapId.empty() && target->mapId != selfMap &&
         coopMapOpenToGuest(groupMap && groupMap(target->mapId), &roster, target->mapId);
}

std::vector<CoopZoneNotice> CoopWhereabouts::update(std::span<const CoopWhere> others,
                                                    std::string_view selfMap, double now) {
  std::vector<CoopZoneNotice> notices;
  std::erase_if(seen_, [&](const auto& entry) {
    return !std::ranges::contains(others, entry.first, &CoopWhere::id);
  });
  for (const CoopWhere& player : others) {
    if (player.mapId.empty()) {
      continue;
    }
    const auto known = seen_.find(player.id);
    if (known == seen_.end()) {
      seen_[player.id] = {.mapId = player.mapId, .zoneKey = zoneOf_(player.mapId)};
      continue;
    }
    Seen& seen = known->second;
    if (seen.mapId == player.mapId) {
      continue;
    }
    seen.mapId = player.mapId;
    std::string zone = zoneOf_(player.mapId);
    if (!selfMap.empty() && player.mapId == selfMap) {
      notices.push_back({.id = player.id, .zoneKey = {}});
      seen.noticedAt = now;
    } else if (!zone.empty() && zone != seen.zoneKey &&
               now - seen.noticedAt >= NoticeEverySeconds) {
      notices.push_back({.id = player.id, .zoneKey = zone});
      seen.noticedAt = now;
    }
    seen.zoneKey = std::move(zone);
  }
  return notices;
}

std::vector<CoopElsewhere> CoopWhereabouts::elsewhere(std::span<const CoopWhere> others,
                                                      std::string_view selfMap) const {
  std::vector<CoopElsewhere> away;
  for (const CoopWhere& player : others) {
    if (!player.mapId.empty() && player.mapId != selfMap) {
      away.push_back({.id = player.id, .zoneKey = zoneOf_(player.mapId)});
    }
  }
  std::ranges::sort(away, {}, &CoopElsewhere::id);
  return away;
}

} // namespace dwe::app
