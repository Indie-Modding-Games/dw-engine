#pragma once

#include <dwe/game/coop/protocol.hpp>

#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// Co-op free roam (#450, apps/docs/architecture/coop-free-roam.md): where the other players of the
// session stand, for the HUD's list of players on other maps and the zone notices.
struct CoopWhere {
  game::coop::PlayerId id = game::coop::HostPlayerId;
  std::string mapId;
  bool fighting = false;

  friend bool operator==(const CoopWhere&, const CoopWhere&) = default;
};

// A player elsewhere: the text key of its map's name (empty when it has none).
struct CoopElsewhere {
  game::coop::PlayerId id = game::coop::HostPlayerId;
  std::string zoneKey;

  friend bool operator==(const CoopElsewhere&, const CoopElsewhere&) = default;
};

struct CoopZoneNotice {
  game::coop::PlayerId id = game::coop::HostPlayerId;
  // Empty when the player came to this player's map.
  std::string zoneKey;

  friend bool operator==(const CoopZoneNotice&, const CoopZoneNotice&) = default;
};

// The players of the session as the roster lists them (a guest), without `self`.
[[nodiscard]] std::vector<CoopWhere> coopWhereOf(const game::coop::Roster& roster,
                                                 game::coop::PlayerId self);

// Whether a guest in free roam may go to map `to`: any map but a group map, and a group map only
// while the roster has the host on it.
[[nodiscard]] bool coopMapOpenToGuest(bool groupMap, const game::coop::Roster* roster,
                                      std::string_view to);

// Whether a player in free roam on map `selfMap` may travel to player `to` («Go to», #450): the
// roster has it on another map, and that map is open (a group map, by `groupMap`, only while the
// host is there).
[[nodiscard]] bool coopTravelOpen(const std::function<bool(std::string_view)>& groupMap,
                                  const game::coop::Roster& roster, game::coop::PlayerId to,
                                  std::string_view selfMap);

class CoopWhereabouts {
public:
  // A zone notice of one player at most this often; one that comes to this map always shows.
  static constexpr double NoticeEverySeconds = 10.0;
  using ZoneOf = std::function<std::string(std::string_view mapId)>;

  explicit CoopWhereabouts(ZoneOf zoneOf) : zoneOf_{std::move(zoneOf)} {}

  // Each tick, the others' maps and this player's: the notices due now. The first place a player
  // is seen at says nothing, nor does a map without a name or with the name it had.
  [[nodiscard]] std::vector<CoopZoneNotice> update(std::span<const CoopWhere> others,
                                                   std::string_view selfMap, double now);
  // The players on another map than `selfMap`, by id.
  [[nodiscard]] std::vector<CoopElsewhere> elsewhere(std::span<const CoopWhere> others,
                                                     std::string_view selfMap) const;
  void reset() { seen_.clear(); }

private:
  struct Seen {
    std::string mapId;
    std::string zoneKey;
    double noticedAt = -NoticeEverySeconds;
  };
  ZoneOf zoneOf_;
  std::map<game::coop::PlayerId, Seen> seen_;
};

} // namespace dwe::app
