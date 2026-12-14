#pragma once

#include <CoopAuthority.hpp>
#include <CoopProtocol.hpp>
#include <Field.hpp>
#include <PeerLink.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/roam/CoopRoamMaps.hpp"
#include "coop/world/CoopHostWorldState.hpp"
#include "coop/world/CoopWorldShare.hpp"
#include "coop/world/CoopWorldState.hpp"

namespace dwe::app {

// The host's free roam setup (CoopHostWorld::freeRoam): the group's maps, the seats the room holds
// and the wild enemies the guests fight on their own.
class CoopHostFreeRoam {
public:
  explicit CoopHostFreeRoam(CoopHostWorldState& state) : s_{&state} {}

  // Free roam (#450): the maps the whole group plays together (story.yaml: coop_group_maps). A
  // guest goes to one only while the host is there, by its seat or by «Go to» too.
  void setGroupMaps(std::function<bool(std::string_view mapId)> groupMap) {
    s_->roaming.groupMap = std::move(groupMap);
  }
  // The seats the room still holds: the guests that dropped within its grace and those coming
  // back. A guest that left in free roam keeps the place it stood on another map than the host's
  // while its seat lasts, and comes back onto it.
  void keepSeats(std::span<const game::coop::PlayerId> held);
  // The seats' places, kept over a world dropped with its last guest and given to the next one.
  [[nodiscard]] std::map<game::coop::PlayerId, game::coop::PlayerPose> seats() const {
    return s_->roaming.seats;
  }
  void restoreSeats(std::map<game::coop::PlayerId, game::coop::PlayerPose> seats) {
    s_->roaming.seats = std::move(seats);
  }
  // Free roam: the wild enemies the guests fight on their own on the maps the host is not on.
  [[nodiscard]] game::coop::NpcEngagements& engagements() { return s_->roaming.maps.engagements(); }

private:
  CoopHostWorldState* s_;
};

// The host's side of the shared world (#353, #354, #355), built when its co-op game links a guest
// and dropped with that game. The authority holds who is in the session and each player's newest
// valid transform; this drives the guests' bodies in the host's field from the states their
// owners report (smoothed, as remote motion), puts them where the host goes, and says what to send.
class CoopHostWorld {
public:
  CoopHostWorld(std::string hostName, std::string hostPartner)
      : state_{std::move(hostName), std::move(hostPartner)} {}

  [[nodiscard]] const game::coop::WorldAuthority& authority() const { return state_.authority; }
  // The room's roam, fixed for the game (#450). In free roam the host's map change takes nobody:
  // only a reload of the same map (a room reset) puts the guests standing on it back at the host.
  void setRoam(game::coop::CoopRoam roam) {
    state_.authority.setRoam(roam);
    state_.ledger.setRoam(roam);
  }
  [[nodiscard]] game::coop::CoopRoam roam() const { return state_.authority.roam(); }
  // Whether guest `id` has a body in the host's field on map `mapId`: always together; in free
  // roam only while it reports that map (or has reported none yet, as it joins at the host).
  [[nodiscard]] bool bodyWanted(game::coop::PlayerId id, std::string_view mapId) const {
    return guestBodyWanted(state_, id, mapId);
  }
  // A guest's handshake completed: its record (none when the session is full), with the id its
  // link gave it when `as` says one (none when that id is taken).
  [[nodiscard]] std::optional<game::coop::PlayerId>
  join(std::string name, std::string partner, net::Millis now,
       std::optional<game::coop::PlayerId> as = {});
  // A guest left, dropped or went quiet: its record and its track go.
  void leave(game::coop::PlayerId id);
  // The roster goes to every guest with the next tick.
  void setPartner(game::coop::PlayerId id, std::string species);
  // A player told its name after it joined (the roster follows with the next tick).
  void rename(game::coop::PlayerId id, std::string name) {
    state_.authority.rename(id, std::move(name));
  }
  // Only PlayerState, PartnerForm, WorldAsk and ItemClaim matter, and in free roam the map leads'
  // messages and «Go to»: a lead's battle goes on to the guest it is for, and a TravelAsk the rules
  // allow (coopTravelOpen, from a free field) puts its guest where the other player stands, both in
  // the next tick's messages.
  void receive(game::coop::PlayerId from, const game::coop::Message& message, net::Millis now);
  // After the host's field tick: the host's pose and map into the authority, the guests' bodies
  // driven or put in place, and what to send (corrections, the roster when it changed).
  // `mapSerial` grows on every map the scene enters; `arrivalExit` is how it entered this one.
  [[nodiscard]] std::vector<CoopOutgoing> tick(game::field::Field& field, std::uint32_t mapSerial,
                                               std::optional<std::int32_t> arrivalExit,
                                               net::Millis now);
  // After the tick, the world's interactions (#357): the host's own changes for every guest, the
  // guests' asks taken (applied here, then sent to everyone) or left out, the guests' claims on
  // chests and ground items answered (the first claim on an item still there gets it), the whole
  // story to a guest that joined and to everyone when the map changed, and the ground's list
  // whenever it changed. The host's own takes need no claim: its game is the world; likewise the
  // guests' poop piles left and eaten (an eat answered).
  [[nodiscard]] CoopWorldShare share(CoopWorldView& view) { return shareHostWorld(state_, view); }
  [[nodiscard]] const game::coop::WorldLedger& ledger() const { return state_.ledger; }
  // Who fights in the host's own battle now (the host's partner and the guests' that joined it):
  // with the guests that report a battle of their own, the roster says who fights (#450).
  void setBattle(std::vector<game::coop::PlayerId> fighters) {
    state_.battle = std::move(fighters);
  }
  // Free roam (#450): for each guest on a map the host is not on, the newest states of the other
  // players there heard within CoopMapPlayersQuiet (MapPlayers), and once an empty list when it no
  // longer shares its map; with them the lead's NPCs for the others on its map. Sent at the
  // snapshots' pace. It also elects the maps' leads (the roster tells them).
  [[nodiscard]] std::vector<CoopOutgoing> mapPlayers(net::Millis now) {
    return hostMapPlayers(state_, now);
  }
  // Guests not to draw on map `mapId`: in a scene of their own (PlayerState::away) or reporting
  // another map.
  [[nodiscard]] std::vector<game::coop::PlayerId> away(std::string_view mapId) const;
  // The players on map `mapId` for the shared battles: a guest that reports another map is not,
  // though the authority still keeps its last pose here until it is put back.
  [[nodiscard]] std::vector<game::coop::PlayerId> playersOn(std::string_view mapId) const;
  [[nodiscard]] const CoopRoamMaps& roamMaps() const { return state_.roaming.maps; }
  [[nodiscard]] CoopHostFreeRoam freeRoam() { return CoopHostFreeRoam{state_}; }

private:
  CoopHostWorldState state_;
};

} // namespace dwe::app
