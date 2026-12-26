#pragma once

#include <CoopProtocol.hpp>
#include <CoopWorldState.hpp>
#include <FieldItems.hpp>
#include <FieldNpcs.hpp>
#include <ItemTable.hpp>
#include <PoopPiles.hpp>
#include <RulesetRandom.hpp>
#include <StoryState.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "field_item_claim.hpp"
#include "field_pile_share.hpp"

namespace dwe::game::field {
class Figures;
class FigureStore;
} // namespace dwe::game::field

namespace dwe::app {

// A world position axis as the wire carries it: rounded and kept within the protocol's bounds.
[[nodiscard]] std::int32_t coopWireCoordinate(float value);

// One game's shared world as co-op reads and writes it (#357, multiplayer.md "Shared world
// interactions"): its story, its ground items and chests, and the live map edits its scripts made
// in the last tick. Built by PlaySession::takeCoopWorld after each tick.
struct CoopWorldView {
  game::story::StoryState* story = nullptr;
  game::field::FieldItems* items = nullptr;
  // Its map's NPCs (a guest takes off the ones the others' battles took off there, #450).
  game::field::FieldNpcs* npcs = nullptr;
  // Names the ground items on the wire.
  const assets::ItemTable* itemTable = nullptr;
  std::string mapId;
  // Grows on every map load (FieldQueries::mapSerial).
  std::uint32_t mapSerial = 0;
  // The field stands on its map: no change fading out or waiting for its map.
  bool settled = false;
  // The doors and mechanisms this game's scripts moved in the last tick (MapObject, MapBlock).
  std::vector<game::coop::WorldEdit> mapEdits;
  // What is shared and what is one player's own (StoryCoopShares::playerOwnTrigger and Variable).
  game::coop::WorldScope shared;
  // A guest's item notice's take waiting for the host (FieldItemsScreen::claim); none on the host.
  FieldItemClaim* claim = nullptr;
  // Every map's piles; `random` moves a guest's pile aside on the host when its tile is taken.
  game::partner::PoopPiles* piles = nullptr;
  ruleset::Random* random = nullptr;
  // A guest's pending piles and eat (FieldPoop::pileShare); null on the host.
  FieldPileShare* pileShare = nullptr;
  // Its map's figures, the map they belong to, which two maps may share
  // (assets::figuresMapOf), and where every map's moved ones are kept.
  const game::field::Figures* figures = nullptr;
  std::string figuresMap;
  game::field::FigureStore* figureStore = nullptr;
};

// A shared fact changed in this game, by another player or by its own scripts, with the value it
// had: what the map head of the map this game stands on decided with (CoopNpcPresence).
struct CoopFactChange {
  game::coop::WorldEdit edit;
  std::int32_t previous = 0;
};

// The story facts as this game and the session last agreed them: what the game changed since is
// its news. Applying the session's values moves the baseline too, so they are never sent back.
class CoopStoryBaseline {
public:
  [[nodiscard]] bool ready() const { return ready_; }
  void reset(const game::story::StoryState& state);
  // The shared facts that differ from the baseline, as edits; the baseline takes them. With
  // `changed`, each is noted there with the value it had.
  [[nodiscard]] std::vector<game::coop::WorldEdit>
  changes(const game::story::StoryState& state, const game::coop::WorldScope& shared,
          std::vector<CoopFactChange>* changed = nullptr);
  // Writes a fact edit into the state and the baseline; whether the state changed. Map and ground
  // edits, and facts the state has no room for, change nothing.
  bool apply(game::story::StoryState& state, const game::coop::WorldEdit& edit);
  // apply, noting the change in `changed` when it made one.
  bool apply(game::story::StoryState& state, const game::coop::WorldEdit& edit,
             std::vector<CoopFactChange>& changed);
  // Whether the state holds a different value for a fact edit (false for anything else).
  [[nodiscard]] static bool differs(const game::story::StoryState& state,
                                    const game::coop::WorldEdit& edit);
  // The state's value of a fact edit's key, as an edit.
  [[nodiscard]] static std::optional<game::coop::WorldEdit>
  current(const game::story::StoryState& state, const game::coop::WorldEdit& edit);

private:
  bool ready_ = false;
  std::vector<bool> triggers_;
  std::vector<std::int32_t> variables_;
};

// A story value (trigger or variable) and a door, mechanism or figure of a map, and whether the
// session shares that edit (every edit without a scope).
[[nodiscard]] bool isCoopFact(const game::coop::WorldEdit& edit);
[[nodiscard]] bool isCoopMapEdit(const game::coop::WorldEdit& edit);
[[nodiscard]] bool coopShared(const game::coop::WorldScope& shared,
                              const game::coop::WorldEdit& edit);
// A tile coordinate as the wire carries it.
[[nodiscard]] std::int16_t coopWireTile(std::int32_t value);

// The whole shared story of a state, as sync messages at `revision`.
[[nodiscard]] std::vector<game::coop::WorldSync> storySync(std::uint32_t revision,
                                                           const game::story::StoryState& state);

// Applies a sync part's shared values to the state and the baseline, noting what changed.
void applyStorySync(game::story::StoryState& state, CoopStoryBaseline& baseline,
                    const game::coop::WorldSync& sync, const game::coop::WorldScope& shared,
                    std::vector<CoopFactChange>& changed);

// A chest whose trigger is set shows taken, wherever its trigger came from (another player took it,
// #357). Returns how many changed.
std::size_t followChestTriggers(game::field::FieldItems& items,
                                const game::story::StoryState& state);

// The host's ground as the guests get it: an id for each item from when it comes to lie there, and
// the list when anything on it changed (or the map did).
class CoopGroundTracker {
public:
  [[nodiscard]] std::optional<game::coop::GroundItems> update(const CoopWorldView& view);
  // The list as last sent, for a guest that needs it again.
  [[nodiscard]] const std::optional<game::coop::GroundItems>& last() const { return last_; }
  // The id the item in `slot` has now (none for an empty slot).
  [[nodiscard]] std::optional<std::uint32_t> idAt(std::size_t slot) const;

private:
  std::optional<game::coop::GroundItems> last_;
  std::uint32_t nextId_ = 1;
};

// A guest's ground on the host's map: the host's list; in free roam, on a map with a lead, that
// lead's list as the host relays it (#450). A pick-up there is claimed by the item's id (ItemClaim)
// and leaves the ground once the list no longer holds it.
class CoopGroundMirror {
public:
  void receive(game::coop::GroundItems ground);
  // The host's id of the item show() laid in `slot` on this map load; none for an item of this
  // game's own ground (off the host's map), which no one else can take.
  [[nodiscard]] std::optional<std::uint32_t> idAt(const CoopWorldView& view,
                                                  std::size_t slot) const;
  // Lays the list of the map this game stands on, unless the ground there is its own (`own`: it
  // leads that map).
  void show(CoopWorldView& view, bool own = false);

private:
  std::map<std::string, game::coop::GroundItems, std::less<>> lists_;
  std::string standsOn_;
  // What show() laid, by slot (0 for none), and on which map load.
  std::vector<std::uint32_t> shown_;
  std::optional<std::uint32_t> shownSerial_;
};

[[nodiscard]] game::coop::PoopPiles pileList(const game::partner::PoopPiles& piles,
                                             std::string_view map);

// That map's piles become the host's; a `restart` list clears every other map's first.
void applyPileList(game::partner::PoopPiles& piles, const game::coop::PoopPiles& list);

// A map's list goes to every guest when its piles change.
class CoopPileTracker {
public:
  // The map's list when it differs from the one last sent.
  [[nodiscard]] std::optional<game::coop::PoopPiles> update(const game::partner::PoopPiles& piles,
                                                            std::string_view map);
  // For a guest that joins or moves to a new map: the host's map first (restarting), then the rest.
  [[nodiscard]] static std::vector<game::coop::PoopPiles>
  sync(const game::partner::PoopPiles& piles, std::string_view hostMap);

private:
  std::map<std::string, std::vector<game::coop::PileEntry>, std::less<>> sent_;
};

} // namespace dwe::app
