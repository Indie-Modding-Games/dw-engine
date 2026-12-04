#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/field/field.hpp>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/snapshot/CoopSnapshot.hpp"
#include "coop/world/CoopGuestWorldState.hpp"
#include "coop/world/CoopWorldShare.hpp"
#include "coop/world/CoopWorldState.hpp"

namespace dwe::app {

// The session as the host's roster last listed it, seen from a guest (CoopGuestWorld::session).
class CoopGuestSession {
public:
  explicit CoopGuestSession(const CoopGuestWorldState& state) : s_{&state} {}

  [[nodiscard]] bool inSession(game::coop::PlayerId id) const;
  // A player that left keeps its bodies while the shown battle still fights with its partner,
  // as the host keeps them until that battle ends.
  [[nodiscard]] bool keepsBodies(game::coop::PlayerId id,
                                 std::span<const game::coop::PlayerId> fighting) const {
    return inSession(id) || std::ranges::contains(fighting, id);
  }
  // The partner species the roster gives player `id` (empty when none).
  [[nodiscard]] std::string partnerOf(game::coop::PlayerId id) const {
    return rosterPartnerOf(*s_, id);
  }
  // Free roam (#450): whether the host's roster makes this game the lead of map `mapId`, and
  // whether another player stands there too.
  [[nodiscard]] bool leads(std::string_view mapId) const { return rosterLeads(*s_, mapId); }
  [[nodiscard]] bool sharesMap(std::string_view mapId) const { return rosterSharesMap(*s_, mapId); }
  // The guest that leads map `mapId`, the players the roster puts there and the session's guests
  // but this one.
  [[nodiscard]] std::optional<game::coop::PlayerId> leadOf(std::string_view mapId) const;
  [[nodiscard]] std::vector<game::coop::PlayerId> playersOn(std::string_view mapId) const;
  [[nodiscard]] std::vector<game::coop::PlayerId> otherGuests() const;
  // Whether the roster puts the host on map `mapId` (true without a roster).
  [[nodiscard]] bool hostOn(std::string_view mapId) const { return rosterHostOn(*s_, mapId); }

private:
  const CoopGuestWorldState* s_;
};

// A guest's side of the shared world: it follows the host's corrections of its own player, keeps
// the host's roster and reports its own transform; it takes no exit of its own (the group goes
// where the host goes).
class CoopGuestWorld {
public:
  using Move = CoopGuestMove;
  using ZoneChange = CoopZoneChange;

  explicit CoopGuestWorld(game::coop::PlayerId self) : state_{self} {}

  [[nodiscard]] game::coop::PlayerId self() const { return state_.self; }
  void receive(const game::coop::Message& message);
  // «Go to» (#450) asked the host for a player on map `mapId`: the host's next correction there
  // is that player's spot.
  void askedToGo(std::string mapId) { state_.placement.goingTo = std::move(mapId); }
  // Before the guest's field tick, with the field and whether it still goes to the map the last
  // move asked for, or its own death holds it on its wake map: the move to make now, if any. Once
  // the player stands where the host said, the reports carry that correction's epoch. Waits
  // CoopZoneLeadTicks first, so the zone notice shows before this game's fade.
  [[nodiscard]] std::optional<Move> apply(const game::field::Field& field, bool moving);
  [[nodiscard]] std::optional<ZoneChange> takeZoneChange() {
    return std::exchange(state_.placement.zoneChange, {});
  }
  [[nodiscard]] bool leadingToZone() const { return state_.placement.zoneLead.has_value(); }
  // After the field tick `tick` (it counts the guest's ticks): the state to report, every few
  // ticks, while the player stands on the map the host put it on. `away`: the player is in a scene
  // of its own (PlayerState::away), reported without a pose.
  [[nodiscard]] std::optional<game::coop::PlayerState> report(const game::field::Field& field,
                                                              bool moving, std::uint64_t tick,
                                                              bool away = false,
                                                              const CoopSceneClips& own = {}) const;
  // The reports say whether this player fights (the markers on the others' island maps).
  void setFighting(bool fighting) { state_.fighting = fighting; }
  // Told at most once a second while the host's roster lists another, so a lost form is retold.
  [[nodiscard]] std::optional<game::coop::PartnerForm> partnerForm(std::string_view species,
                                                                   std::uint64_t tick);
  // The session's players as the host last listed them (none before its first roster).
  [[nodiscard]] const std::optional<game::coop::Roster>& roster() const { return state_.roster; }
  [[nodiscard]] CoopGuestSession session() const { return CoopGuestSession{state_}; }
  // After the tick, the world's interactions (#357): what this game changed of the shared world
  // goes to the host as an ask, and the item notice's take as a claim; the host's changes and
  // syncs are applied once each, in order; on the host's map the ground is the host's; the host's
  // answer to the claim goes to the notice. Poop piles go through the host likewise.
  [[nodiscard]] CoopWorldShare share(CoopWorldView& view) { return shareGuestWorld(state_, view); }
  [[nodiscard]] std::uint32_t worldRevision() const { return state_.world.replica.revision(); }
  // Every CoopLeadTicks while it leads a map someone else stands on: its NPCs for the others
  // there; every CoopLeadAloneTicks alone there, for the host to take them over if it comes.
  [[nodiscard]] std::optional<game::coop::LeadNpcs> leadNpcs(const game::field::Field& field,
                                                             std::uint64_t tick);
  // Free roam (#450): the battle messages of a map lead's battles the host relayed, in order
  // (CoopLeadBattles).
  [[nodiscard]] std::vector<game::coop::LeadBattle> takeLeadBattles() {
    return std::exchange(state_.inbox.leadBattles, {});
  }
  // The enemies of a battle this game ran on its map: the ones of them it takes off are told to
  // the others there (not the NPCs that only left its screen).
  void noteFought(std::span<const std::int16_t> enemies) {
    state_.lead.fought.insert(enemies.begin(), enemies.end());
  }

private:
  CoopGuestWorldState state_;
};

} // namespace dwe::app
