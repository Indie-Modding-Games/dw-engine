#pragma once

#include <CoopAuthority.hpp>
#include <CoopProtocol.hpp>
#include <Field.hpp>
#include <MapDocument.hpp>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "coop/world/CoopWorldShare.hpp"
#include "coop/world/CoopWorldState.hpp"

namespace dwe::app {

// A guest waits this many ticks before the host's move to another map, so the zone notice shows
// before this game's fade.
inline constexpr std::uint32_t CoopZoneLeadTicks = 45;
// Every CoopLeadTicks while a guest leads a map someone else stands on: its NPCs for the others
// there; every CoopLeadAloneTicks alone there, for the host to take them over if it comes.
inline constexpr std::uint64_t CoopLeadTicks = 3;
inline constexpr std::uint64_t CoopLeadAloneTicks = 30;

// Where the host put a guest's player and the field has yet to take it: on this map a place, on
// another a map change that arrives at the host's spot (CoopViews::moveCoopSelf). `reload`: the
// host reloaded the group's map (a script's warp reset the room), so this game reloads too.
// `beside`: the spot is the player this one goes to, so it stands next to it.
struct CoopGuestMove {
  std::string map;
  std::optional<std::int32_t> exit;
  assets::SpawnPoint at;
  bool reload = false;
  bool beside = false;
};

// The host's move to another map, once per change, when its lead starts.
struct CoopZoneChange {
  std::string map;
  std::uint16_t epoch = 0;
};

// The host's corrections of this guest's player and how far the field took them.
struct CoopGuestPlacement {
  // «Go to» asked the host for a player on this map.
  std::optional<std::string> goingTo;
  bool pendingBeside = false;
  // The newest correction applied: states carry it so the host drops ones from before.
  std::uint16_t epoch = 0;
  std::optional<game::coop::PlayerCorrection> pending;
  // The move asked for `pending`, until the field arrives.
  bool asked = false;
  std::string placedOn;
  std::optional<std::uint32_t> zoneLead;
  std::optional<CoopZoneChange> zoneChange;
};

// The host's messages waiting for the next share, in the order they came.
struct CoopGuestInbox {
  // The host's changes and syncs.
  std::vector<game::coop::Message> world;
  std::vector<game::coop::ClaimAnswer> answers;
  std::vector<game::coop::PoopPiles> piles;
  std::vector<game::coop::PileAnswer> pileAnswers;
  std::vector<game::coop::GroundTaken> groundTaken;
  std::vector<game::coop::NpcsGone> gone;
  std::vector<game::coop::LeadBattle> leadBattles;
};

// Free roam (#450): this guest as the lead of the map it stands on.
struct CoopGuestLead {
  bool leading = false;
  CoopGroundTracker ground;
  std::optional<std::uint32_t> goneSerial;
  std::set<std::int16_t> goneKnown;
  std::set<std::int16_t> fought;
  std::uint32_t tick = 0;
};

// The shared world as this guest keeps it.
struct CoopGuestReplica {
  game::coop::WorldReplica replica;
  CoopStoryBaseline facts;
  CoopGroundMirror ground;
  std::uint32_t claims = 0;
  std::uint32_t pileAsks = 0;
  // The host's map edits that came while this game was loading their map, for once it stands there.
  std::vector<game::coop::WorldEdit> heldEdits;
  std::string heldMap;
  // The map load whose figures this game asked the host for.
  std::optional<std::uint32_t> figuresSerial;
};

// What CoopGuestWorld keeps (CoopGuest*.cpp work on it).
struct CoopGuestWorldState {
  explicit CoopGuestWorldState(game::coop::PlayerId id) : self{id} {}

  game::coop::PlayerId self;
  bool fighting = false;
  CoopGuestPlacement placement;
  CoopGuestInbox inbox;
  CoopGuestLead lead;
  CoopGuestReplica world;
  std::optional<game::coop::Roster> roster;
  std::string formSent;
  std::optional<std::uint64_t> formSentAt;
};

// The roster's answers (CoopGuestWorld.cpp).
[[nodiscard]] bool rosterLeads(const CoopGuestWorldState& s, std::string_view mapId);
[[nodiscard]] bool rosterHostOn(const CoopGuestWorldState& s, std::string_view mapId);
[[nodiscard]] bool rosterSharesMap(const CoopGuestWorldState& s, std::string_view mapId);
[[nodiscard]] std::string rosterPartnerOf(const CoopGuestWorldState& s, game::coop::PlayerId id);

// The guest's share (CoopGuestShare.cpp).
[[nodiscard]] CoopWorldShare shareGuestWorld(CoopGuestWorldState& s, CoopWorldView& view);

} // namespace dwe::app
