#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/game/coop/authority.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/net/peer_link.hpp>

#include <glm/vec3.hpp>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/roam/CoopRoamMaps.hpp"
#include "coop/snapshot/CoopSnapshot.hpp"
#include "coop/world/CoopWorldState.hpp"

namespace dwe::app {

class FieldScene;
struct PresentedCoopWorld;

// A field character's pose as the session keeps it, and back (the wire's integral units).
[[nodiscard]] game::coop::PlayerPose coopPoseOf(std::string mapId,
                                                const game::field::CharacterState& state);
[[nodiscard]] game::field::CharacterState fieldStateOf(const game::coop::TrackedPose& pose);
[[nodiscard]] scene::Motion sceneMotionOf(game::coop::Motion motion);
// Where a pose puts a player arriving on its map (FieldScene::moveCoopSelf).
[[nodiscard]] assets::SpawnPoint coopSpawnOf(const game::coop::PlayerPose& pose);

// A message for one other player of the session.
struct CoopOutgoing {
  game::coop::PlayerId to = game::coop::HostPlayerId;
  game::coop::Message message;
};

// What a game takes from the shared world in a tick (#357): the messages to send, the other
// players' live map edits for its scene (applyCoopMapEdits), the shared facts they changed in its
// story and the ones its own scripts changed (for the NPCs its map head puts on the map:
// CoopNpcPresence).
struct CoopWorldShare {
  std::vector<CoopOutgoing> out;
  std::vector<game::coop::WorldEdit> mapEdits;
  std::vector<CoopFactChange> facts;
  std::vector<CoopFactChange> ownFacts;
};

// The host's side of the shared world (#353, #354, #355), built when its co-op game links a guest
// and dropped with that game. The authority holds who is in the session and each player's newest
// valid transform; this drives the guests' bodies in the host's field from the states their
// owners report (smoothed, as remote motion), puts them where the host goes, and says what to send.
class CoopHostWorld {
public:
  CoopHostWorld(std::string hostName, std::string hostPartner);

  [[nodiscard]] const game::coop::WorldAuthority& authority() const { return authority_; }
  // The room's roam, fixed for the game (#450). In free roam the host's map change takes nobody:
  // only a reload of the same map (a room reset) puts the guests standing on it back at the host.
  void setRoam(game::coop::CoopRoam roam) {
    authority_.setRoam(roam);
    ledger_.setRoam(roam);
  }
  [[nodiscard]] game::coop::CoopRoam roam() const { return authority_.roam(); }
  // Free roam (#450): the maps the whole group plays together (story.yaml: coop_group_maps). A
  // guest goes to one only while the host is there, by its seat or by «Go to» too.
  void setGroupMaps(std::function<bool(std::string_view mapId)> groupMap) {
    groupMap_ = std::move(groupMap);
  }
  // The seats the room still holds: the guests that dropped within its grace and those coming
  // back. A guest that left in free roam keeps the place it stood on another map than the host's
  // while its seat lasts, and comes back onto it.
  void keepSeats(std::span<const game::coop::PlayerId> held);
  // The seats' places, kept over a world dropped with its last guest and given to the next one.
  [[nodiscard]] std::map<game::coop::PlayerId, game::coop::PlayerPose> seats() const {
    return seats_;
  }
  void restoreSeats(std::map<game::coop::PlayerId, game::coop::PlayerPose> seats) {
    seats_ = std::move(seats);
  }
  // Whether guest `id` has a body in the host's field on map `mapId`: always together; in free
  // roam only while it reports that map (or has reported none yet, as it joins at the host).
  [[nodiscard]] bool bodyWanted(game::coop::PlayerId id, std::string_view mapId) const;
  // A guest's handshake completed: its record (none when the session is full), with the id its
  // link gave it when `as` says one (none when that id is taken).
  [[nodiscard]] std::optional<game::coop::PlayerId>
  join(std::string name, std::string partner, net::Millis now,
       std::optional<game::coop::PlayerId> as = {});
  // A guest left, dropped or went quiet: its record and its track go.
  void leave(game::coop::PlayerId id);
  // The roster goes to every guest with the next tick.
  void setPartner(game::coop::PlayerId id, std::string species);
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
  [[nodiscard]] CoopWorldShare share(CoopWorldView& view);
  [[nodiscard]] const game::coop::WorldLedger& ledger() const { return ledger_; }
  // Who fights in the host's own battle now (the host's partner and the guests' that joined it):
  // with the guests that report a battle of their own, the roster says who fights (#450).
  void setBattle(std::vector<game::coop::PlayerId> fighters) { battle_ = std::move(fighters); }
  // Free roam (#450): for each guest on a map the host is not on, the newest states of the other
  // players there heard within MapPlayersQuiet (MapPlayers), and once an empty list when it no
  // longer shares its map; with them the lead's NPCs for the others on its map. Sent at the
  // snapshots' pace. It also elects the maps' leads (the roster tells them).
  static constexpr net::Millis MapPlayersQuiet{1000};
  // A lead keeps its map through a hitch: it hands it over once unheard for LeadQuiet and for
  // LeadQuietPaces of these calls, so a slow frame on either side drops nobody.
  static constexpr net::Millis LeadQuiet{3000};
  static constexpr std::uint32_t LeadQuietPaces = 40;
  [[nodiscard]] std::vector<CoopOutgoing> mapPlayers(net::Millis now);
  // Guests not to draw on map `mapId`: in a scene of their own (PlayerState::away) or reporting
  // another map.
  [[nodiscard]] std::vector<game::coop::PlayerId> away(std::string_view mapId) const;
  // The players on map `mapId` for the shared battles: a guest that reports another map is not,
  // though the authority still keeps its last pose here until it is put back.
  [[nodiscard]] std::vector<game::coop::PlayerId> playersOn(std::string_view mapId) const;
  // Free roam: the wild enemies the guests fight on their own on the maps the host is not on.
  [[nodiscard]] game::coop::NpcEngagements& engagements() { return roamMaps_.engagements(); }
  [[nodiscard]] const CoopRoamMaps& roamMaps() const { return roamMaps_; }

private:
  struct OwnerHeld;
  // `partner` smooths the guest's partner as its body; without it the partner follows the body.
  void showHeld(game::field::Field& field, game::coop::PlayerId id, const OwnerHeld& held,
                std::optional<game::field::CharacterState> partner = std::nullopt);
  [[nodiscard]] std::optional<game::field::CharacterState>
  partnerAt(game::coop::PlayerId id, std::string_view mapId, net::Millis now) const;
  void forgetTracks(game::coop::PlayerId id);
  // Puts guest `id` at `pose` on another map than the one it reports: its whereabouts follow at
  // once, and its states keep to them until they carry the new epoch.
  [[nodiscard]] std::optional<game::coop::PlayerCorrection>
  moveTo(game::coop::PlayerId id, const game::coop::PlayerPose& pose);
  [[nodiscard]] std::optional<game::coop::PlayerCorrection> travel(game::coop::PlayerId from,
                                                                   game::coop::PlayerId to);
  // Whether a claim's item is still there; taking it off the world (and telling the guests) if so.
  bool grant(CoopWorldView& view, game::coop::PlayerId from, const game::coop::ItemClaim& claim,
             CoopWorldShare& share, bool& chestsMayChange);
  // In arrival order, each once.
  void takePileAsks(CoopWorldView& view, CoopWorldShare& share);
  // Free roam: the map edit log follows who stands where, and a guest that comes to a map gets its
  // live edits (MapEdits).
  void shareMapEdits(const CoopWorldView& view, CoopWorldShare& share);

  game::coop::WorldAuthority authority_;
  game::coop::WorldLedger ledger_;
  CoopStoryBaseline facts_;
  CoopGroundTracker ground_;
  CoopPileTracker piles_;
  std::vector<std::pair<game::coop::PlayerId, game::coop::PileAsk>> pileAsks_;
  std::map<game::coop::PlayerId, std::uint32_t> lastPileAsk_;
  std::vector<std::pair<game::coop::PlayerId, game::coop::WorldAsk>> asks_;
  std::vector<std::pair<game::coop::PlayerId, game::coop::ItemClaim>> claims_;
  // Each guest's last claim answered: a claim sent again is answered once.
  std::map<game::coop::PlayerId, std::uint32_t> lastClaim_;
  // Guests sent the whole story since they joined, and the map load it was last sent for.
  std::set<game::coop::PlayerId> synced_;
  std::optional<std::uint32_t> syncSerial_;
  std::map<game::coop::PlayerId, game::coop::PoseTrack> tracks_;
  std::map<game::coop::PlayerId, game::coop::PoseTrack> partnerTracks_;
  struct OwnerHeld {
    std::optional<game::coop::ActionClip> action;
    std::optional<game::coop::HeldPartner> partner;
  };
  std::map<game::coop::PlayerId, OwnerHeld> held_;
  // Guests put in the field on the current map (the others get a correction on the next tick).
  std::set<game::coop::PlayerId> placed_;
  std::optional<std::uint32_t> mapSerial_;
  std::string mapOfSerial_;
  std::uint32_t rosterSent_ = 0;
  std::map<game::coop::PlayerId, game::coop::StateVerdict> verdicts_;
  struct Whereabouts {
    std::uint32_t sequence = 0;
    std::string mapId;
    bool away = false;
    bool fighting = false;
  };
  std::map<game::coop::PlayerId, Whereabouts> whereabouts_;
  std::uint32_t paces_ = 0;
  std::map<game::coop::PlayerId, std::uint32_t> heardPace_;
  std::map<game::coop::PlayerId, std::uint16_t> movedEpoch_;
  std::function<bool(std::string_view)> groupMap_;
  // Free roam: the places the held seats keep, and those of the guests that came back to theirs.
  std::map<game::coop::PlayerId, game::coop::PlayerPose> seats_;
  std::map<game::coop::PlayerId, game::coop::PlayerPose> returning_;
  std::vector<std::pair<game::coop::PlayerId, game::coop::TravelAsk>> travels_;
  // Free roam (#450): each guest's newest state for the others on its map, the guests told their
  // map's players last time, the live map edits of the maps someone stands on and the map each
  // guest was last sent them for.
  std::map<game::coop::PlayerId, game::coop::PlayerState> states_;
  std::set<game::coop::PlayerId> sharing_;
  game::coop::MapEditLog mapEdits_;
  std::map<game::coop::PlayerId, std::string> editsSentFor_;
  std::string hostMap_;
  std::vector<game::coop::PlayerId> battle_;
  CoopRoamMaps roamMaps_;
  // The host's map its ground was last sent to each guest for (free roam drops the others').
  std::map<game::coop::PlayerId, std::string> groundSentFor_;
  // Free roam (#450): a map lead's battle messages on their way to the other guest.
  std::vector<CoopOutgoing> leadBattles_;
  // The map the host came to from a lead (CoopRoamMaps::handOver), for its first ArrivalTicks:
  // its NPCs start where the lead's game had them, each once, as they appear.
  static constexpr std::uint32_t ArrivalTicks = 60;
  struct Arrival {
    CoopRoamMaps::HandOver handOver;
    std::set<std::size_t> placed;
    std::uint32_t ticks = 0;
  };
  std::optional<Arrival> arrival_;
  void takeOverNpcs(game::field::Field& field);
};

// A guest's side of the shared world: it follows the host's corrections of its own player, keeps
// the host's roster and reports its own transform; it takes no exit of its own (the group goes
// where the host goes).
class CoopGuestWorld {
public:
  explicit CoopGuestWorld(game::coop::PlayerId self) : self_{self} {}

  [[nodiscard]] game::coop::PlayerId self() const { return self_; }
  void receive(const game::coop::Message& message);
  // Where the host put this guest's player and the field has yet to take it: on this map a place,
  // on another a map change that arrives at the host's spot (FieldScene::moveCoopSelf). `reload`:
  // the host reloaded the group's map (a script's warp reset the room), so this game reloads too.
  // `beside`: the spot is the player this one goes to, so it stands next to it.
  struct Move {
    std::string map;
    std::optional<std::int32_t> exit;
    assets::SpawnPoint at;
    bool reload = false;
    bool beside = false;
  };
  // «Go to» (#450) asked the host for a player on map `mapId`: the host's next correction there
  // is that player's spot.
  void askedToGo(std::string mapId) { goingTo_ = std::move(mapId); }
  // Before the guest's field tick, with the field and whether it still goes to the map the last
  // move asked for, or its own death holds it on its wake map: the move to make now, if any. Once
  // the player stands where the host said, the reports carry that correction's epoch. Waits
  // ZoneLeadTicks first, so the zone notice shows before this game's fade.
  [[nodiscard]] std::optional<Move> apply(const game::field::Field& field, bool moving);
  static constexpr std::uint32_t ZoneLeadTicks = 45;
  // Once per change, when its lead starts.
  struct ZoneChange {
    std::string map;
    std::uint16_t epoch = 0;
  };
  [[nodiscard]] std::optional<ZoneChange> takeZoneChange() {
    return std::exchange(zoneChange_, {});
  }
  [[nodiscard]] bool leadingToZone() const { return zoneLead_.has_value(); }
  // After the field tick `tick` (it counts the guest's ticks): the state to report, every few
  // ticks, while the player stands on the map the host put it on. `away`: the player is in a scene
  // of its own (PlayerState::away), reported without a pose.
  [[nodiscard]] std::optional<game::coop::PlayerState> report(const game::field::Field& field,
                                                              bool moving, std::uint64_t tick,
                                                              bool away = false,
                                                              const CoopSceneClips& own = {}) const;
  // The reports say whether this player fights (the markers on the others' island maps).
  void setFighting(bool fighting) { fighting_ = fighting; }
  // Told at most once a second while the host's roster lists another, so a lost form is retold.
  [[nodiscard]] std::optional<game::coop::PartnerForm> partnerForm(std::string_view species,
                                                                   std::uint64_t tick);
  // The session's players as the host last listed them (none before its first roster).
  [[nodiscard]] const std::optional<game::coop::Roster>& roster() const { return roster_; }
  [[nodiscard]] bool inSession(game::coop::PlayerId id) const;
  // A player that left keeps its bodies while the shown battle still fights with its partner,
  // as the host keeps them until that battle ends.
  [[nodiscard]] bool keepsBodies(game::coop::PlayerId id,
                                 std::span<const game::coop::PlayerId> fighting) const {
    return inSession(id) || std::ranges::contains(fighting, id);
  }
  // The partner species the roster gives player `id` (empty when none).
  [[nodiscard]] std::string partnerOf(game::coop::PlayerId id) const;
  // After the tick, the world's interactions (#357): what this game changed of the shared world
  // goes to the host as an ask, and the item notice's take as a claim; the host's changes and
  // syncs are applied once each, in order; on the host's map the ground is the host's; the host's
  // answer to the claim goes to the notice. Poop piles go through the host likewise.
  [[nodiscard]] CoopWorldShare share(CoopWorldView& view);
  [[nodiscard]] std::uint32_t worldRevision() const { return replica_.revision(); }
  // Free roam (#450): whether the host's roster makes this game the lead of map `mapId`, and
  // whether another player stands there too.
  [[nodiscard]] bool leads(std::string_view mapId) const;
  [[nodiscard]] bool sharesMap(std::string_view mapId) const;
  // The guest that leads map `mapId`, the players the roster puts there and the session's guests
  // but this one.
  [[nodiscard]] std::optional<game::coop::PlayerId> leadOf(std::string_view mapId) const;
  [[nodiscard]] std::vector<game::coop::PlayerId> playersOn(std::string_view mapId) const;
  [[nodiscard]] std::vector<game::coop::PlayerId> otherGuests() const;
  // Whether the roster puts the host on map `mapId` (true without a roster).
  [[nodiscard]] bool hostOn(std::string_view mapId) const;
  // Every LeadTicks while it leads a map someone else stands on: its NPCs for the others there;
  // every LeadAloneTicks alone there, for the host to take them over if it comes.
  static constexpr std::uint64_t LeadTicks = 3;
  static constexpr std::uint64_t LeadAloneTicks = 30;
  [[nodiscard]] std::optional<game::coop::LeadNpcs> leadNpcs(const game::field::Field& field,
                                                             std::uint64_t tick);
  // The enemies of a battle this game ran on its map: the ones of them it takes off are told to
  // the others there (not the NPCs that only left its screen).
  // Free roam (#450): the battle messages of a map lead's battles the host relayed, in order
  // (CoopLeadBattles).
  [[nodiscard]] std::vector<game::coop::LeadBattle> takeLeadBattles() {
    return std::exchange(leadBattles_, {});
  }
  void noteFought(std::span<const std::int16_t> enemies) {
    fought_.insert(enemies.begin(), enemies.end());
  }

private:
  // Sends the notice's take to the host (an item of this game's own ground is granted at once).
  void claim(const CoopWorldView& view, CoopWorldShare& share);
  void sharePiles(CoopWorldView& view, CoopWorldShare& share);
  void takeMapEdit(const CoopWorldView& view, const game::coop::WorldEdit& edit,
                   CoopWorldShare& share);
  // Free roam: the lead's own ground for the host (and the items the host gave the others), the
  // NPCs the others' battles took off this map and the ones this game's took off for them.
  void shareLeadGround(CoopWorldView& view, CoopWorldShare& share);
  void shareGoneNpcs(CoopWorldView& view, CoopWorldShare& share);

  game::coop::PlayerId self_;
  bool fighting_ = false;
  std::optional<std::string> goingTo_;
  bool pendingBeside_ = false;
  game::coop::WorldReplica replica_;
  CoopStoryBaseline facts_;
  CoopGroundMirror ground_;
  // The host's changes and syncs, in the order they came.
  std::vector<game::coop::Message> worldIn_;
  std::uint32_t claims_ = 0;
  std::vector<game::coop::ClaimAnswer> answers_;
  std::vector<game::coop::PoopPiles> pilesIn_;
  std::vector<game::coop::PileAnswer> pileAnswers_;
  std::uint32_t pileAsks_ = 0;
  // The newest correction applied: states carry it so the host drops ones from before.
  std::uint16_t epoch_ = 0;
  std::optional<game::coop::PlayerCorrection> pending_;
  // The move asked for pending_, until the field arrives.
  bool asked_ = false;
  std::string placedOn_;
  std::optional<std::uint32_t> zoneLead_;
  std::optional<ZoneChange> zoneChange_;
  // The host's map edits that came while this game was loading their map, for once it stands there.
  std::vector<game::coop::WorldEdit> heldEdits_;
  std::string heldMap_;
  std::optional<game::coop::Roster> roster_;
  bool leading_ = false;
  CoopGroundTracker leadGround_;
  std::vector<game::coop::GroundTaken> groundTaken_;
  std::vector<game::coop::NpcsGone> goneIn_;
  std::vector<game::coop::LeadBattle> leadBattles_;
  std::optional<std::uint32_t> goneSerial_;
  std::set<std::int16_t> goneKnown_;
  std::set<std::int16_t> fought_;
  std::uint32_t leadTick_ = 0;
  std::string formSent_;
  std::optional<std::uint64_t> formSentAt_;
};

// The presence check of what is shared per map, such as battles (#351): whether `player` stands on
// `field`'s map by the session's presence query (`here`: the host's WorldAuthority::playersOn or a
// guest's CoopGameplayBridge::playersOn, for that map), with the field not between maps.
[[nodiscard]] bool coopPlayerHere(const game::field::Field& field,
                                  std::span<const game::coop::PlayerId> here,
                                  game::coop::PlayerId player);

// The guest's side, against its scene: the host's move of its player, before the field tick. While
// `ownDeath` (PlaySession::ownDeathHoldsMap) the move waits: the guest's partner dies and is reborn
// on its own wake map, as in its solo game.
void applyCoopMove(FieldScene& scene, CoopGuestWorld& guest, bool ownDeath);

// The other players' doors and mechanisms on this game's map (#357), as its own scripts' edits.
void applyCoopMapEdits(FieldScene& scene, std::span<const game::coop::WorldEdit> edits);

// A guest draws the other players of the session as the host's snapshot smoothed for this frame
// shows them (`world`; none before the first): each player and its partner by id, hidden while
// the guest is not on that map, and gone once the roster no longer lists the player.
// `hostPartner` is the host's partner species for a roster that does not give it.
void presentCoopPlayers(FieldScene& scene, const PresentedCoopWorld* world,
                        const CoopGuestWorld& guest, std::string_view hostPartner,
                        std::span<const game::coop::PlayerId> fighting);

} // namespace dwe::app
