#pragma once

#include <CoopAuthority.hpp>
#include <CoopProtocol.hpp>
#include <Field.hpp>
#include <PeerLink.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/roam/CoopRoamMaps.hpp"
#include "coop/world/CoopWorldShare.hpp"
#include "coop/world/CoopWorldState.hpp"

namespace dwe::app {

// Free roam (#450): for each guest on a map the host is not on, the newest states of the other
// players there heard within CoopMapPlayersQuiet (MapPlayers).
inline constexpr net::Millis CoopMapPlayersQuiet{1000};
// A lead keeps its map through a hitch: it hands it over once unheard for CoopLeadQuiet and for
// CoopLeadQuietPaces of CoopHostWorld::mapPlayers' calls, so a slow frame on either side drops
// nobody.
inline constexpr net::Millis CoopLeadQuiet{3000};
inline constexpr std::uint32_t CoopLeadQuietPaces = 40;

// The guests' asks waiting for the host's next share (and tick): world edits, item claims, pile
// asks, «Go to» and the map leads' battles.
struct CoopHostAsks {
  std::vector<std::pair<game::coop::PlayerId, game::coop::PileAsk>> piles;
  std::map<game::coop::PlayerId, std::uint32_t> lastPile;
  std::vector<std::pair<game::coop::PlayerId, game::coop::WorldAsk>> world;
  std::vector<std::pair<game::coop::PlayerId, game::coop::ItemClaim>> claims;
  // Each guest's last claim answered: a claim sent again is answered once.
  std::map<game::coop::PlayerId, std::uint32_t> lastClaim;
  std::vector<std::pair<game::coop::PlayerId, game::coop::TravelAsk>> travels;
  // The NPCs a guest's own battle took off the host's map.
  std::vector<game::coop::NpcsGone> gone;
  // Free roam (#450): a map lead's battle messages on their way to the other guest.
  std::vector<CoopOutgoing> leadBattles;
};

// What a guest holds or plays as its owner reported it.
struct CoopOwnerHeld {
  std::optional<game::coop::ActionClip> action;
  std::optional<game::coop::HeldPartner> partner;
};

// The map the host came to from a lead (CoopRoamMaps::handOver), for its first ticks: its NPCs
// start where the lead's game had them, each once, as they appear.
struct CoopHostArrival {
  CoopRoamMaps::HandOver handOver;
  std::set<std::size_t> placed;
  std::uint32_t ticks = 0;
};

// The guests' bodies in the host's field: their tracks, what they hold, and the map they were put
// on.
struct CoopHostBodies {
  std::map<game::coop::PlayerId, game::coop::PoseTrack> tracks;
  std::map<game::coop::PlayerId, game::coop::PoseTrack> partnerTracks;
  std::map<game::coop::PlayerId, CoopOwnerHeld> held;
  // Guests put in the field on the current map (the others get a correction on the next tick).
  std::set<game::coop::PlayerId> placed;
  std::optional<std::uint32_t> mapSerial;
  std::string mapOfSerial;
  std::map<game::coop::PlayerId, game::coop::StateVerdict> verdicts;
  std::optional<CoopHostArrival> arrival;
};

// Where a guest says it stands.
struct CoopGuestWhereabouts {
  std::uint32_t sequence = 0;
  std::string mapId;
  bool away = false;
  bool fighting = false;
  // When it first said it was on this map; none while it has not.
  std::optional<net::Millis> arrivedAt;
};

// Free roam (#450): where each guest stands, the seats the room holds, and what the guests on
// another map than the host's get of it.
struct CoopHostRoaming {
  std::map<game::coop::PlayerId, CoopGuestWhereabouts> whereabouts;
  std::uint32_t paces = 0;
  std::map<game::coop::PlayerId, std::uint32_t> heardPace;
  std::map<game::coop::PlayerId, std::uint16_t> movedEpoch;
  std::function<bool(std::string_view)> groupMap;
  // The places the held seats keep, and those of the guests that came back to theirs.
  std::map<game::coop::PlayerId, game::coop::PlayerPose> seats;
  std::map<game::coop::PlayerId, game::coop::PlayerPose> returning;
  // Each guest's newest state for the others on its map, the guests told their map's players last
  // time, the live map edits of the maps someone stands on and the map each guest was last sent
  // them for.
  std::map<game::coop::PlayerId, game::coop::PlayerState> states;
  std::set<game::coop::PlayerId> sharing;
  game::coop::MapEditLog mapEdits;
  // The map the figures of each map a guest came to belong to, by the number of its id
  // (coopFiguresAsk).
  std::map<std::int32_t, std::string> figuresMaps;
  // The host's own map's, and the figure its player rides there (CoopRiders.hpp).
  std::string hostFiguresMap;
  std::optional<std::int32_t> hostRiding;
  std::map<game::coop::PlayerId, std::string> editsSentFor;
  std::string hostMap;
  // The host's map its ground was last sent to each guest for (free roam drops the others').
  std::map<game::coop::PlayerId, std::string> groundSentFor;
  CoopRoamMaps maps;
};

// What the guests were last sent of the host's world.
struct CoopHostSync {
  CoopStoryBaseline facts;
  CoopGroundTracker ground;
  CoopPileTracker piles;
  // Guests sent the whole story since they joined, and the map load it was last sent for.
  std::set<game::coop::PlayerId> synced;
  std::optional<std::uint32_t> serial;
  std::uint32_t rosterSent = 0;
};

// What CoopHostWorld keeps (CoopHost*.cpp work on it).
struct CoopHostWorldState {
  CoopHostWorldState(std::string hostName, std::string hostPartner)
      : authority{std::move(hostName), std::move(hostPartner)} {}

  game::coop::WorldAuthority authority;
  game::coop::WorldLedger ledger;
  CoopHostAsks asks;
  CoopHostBodies bodies;
  CoopHostRoaming roaming;
  CoopHostSync sync;
  // Who fights in the host's own battle now.
  std::vector<game::coop::PlayerId> battle;
};

// The host's field tick for its guests' bodies (CoopHostBodies.cpp).
[[nodiscard]] std::vector<CoopOutgoing> tickHostBodies(CoopHostWorldState& s,
                                                       game::field::Field& field,
                                                       std::optional<std::int32_t> arrivalExit,
                                                       net::Millis now);
// A guest's state: its whereabouts, and its pose for its body once the authority takes it.
void receiveGuestState(CoopHostWorldState& s, game::coop::PlayerId from,
                       const game::coop::PlayerState& state, net::Millis now);
void forgetTracks(CoopHostWorldState& s, game::coop::PlayerId id);
// Puts guest `id` at `pose` on another map than the one it reports: its whereabouts follow at
// once, and its states keep to them until they carry the new epoch.
[[nodiscard]] std::optional<game::coop::PlayerCorrection>
moveGuestTo(CoopHostWorldState& s, game::coop::PlayerId id, const game::coop::PlayerPose& pose);

// Free roam (CoopHostRoam.cpp).
[[nodiscard]] bool guestBodyWanted(const CoopHostWorldState& s, game::coop::PlayerId id,
                                   std::string_view mapId);
// A new map load: the bodies to place again and the lead's NPCs to take over.
void enterHostMap(CoopHostWorldState& s, std::uint32_t mapSerial, const std::string& mapId,
                  net::Millis now);
void takeOverNpcs(CoopHostWorldState& s, game::field::Field& field);
// The «Go to» asks the rules allow, as corrections.
void takeTravels(CoopHostWorldState& s, std::vector<CoopOutgoing>& out);
void receiveRoamMessage(CoopHostWorldState& s, game::coop::PlayerId from,
                        const game::coop::Message& message, net::Millis now);
[[nodiscard]] std::vector<CoopOutgoing> hostMapPlayers(CoopHostWorldState& s, net::Millis now);

// The host's share (CoopHostShare.cpp).
[[nodiscard]] CoopWorldShare shareHostWorld(CoopHostWorldState& s, CoopWorldView& view);

} // namespace dwe::app
