// The host's share of the world's interactions (#357): its own changes for every guest, the guests'
// asks and claims judged in the order they came, their poop piles, and the whole story to a guest
// that joined.
#include <CoreLog.hpp>
#include <MapDocument.hpp>

#include <algorithm>
#include <iterator>
#include <span>
#include <utility>

#include "coop/world/CoopFigures.hpp"
#include "coop/world/CoopHostWorldState.hpp"
#include "coop/world/CoopRiders.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

std::vector<CoopOutgoing> toEveryGuest(const coop::WorldAuthority& authority,
                                       const coop::Message& message) {
  std::vector<CoopOutgoing> out;
  for (const coop::PlayerRecord& record : authority.players()) {
    if (record.id != coop::HostPlayerId) {
      out.push_back({.to = record.id, .message = message});
    }
  }
  return out;
}

void append(std::vector<CoopOutgoing>& to, std::vector<CoopOutgoing> more) {
  to.insert(to.end(), std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
}

void tellChanges(CoopHostWorldState& s, std::string_view mapId,
                 std::span<const coop::WorldEdit> edits, CoopWorldShare& share) {
  for (const coop::WorldChange& change : s.ledger.record(mapId, edits)) {
    append(share.out, toEveryGuest(s.authority, change));
  }
}

void tellGround(CoopHostWorldState& s, CoopWorldView& view, CoopWorldShare& share) {
  if (auto ground = s.sync.ground.update(view)) {
    append(share.out, toEveryGuest(s.authority, *ground));
  }
}

void tellPiles(CoopHostWorldState& s, const CoopWorldView& view, std::string_view mapId,
               CoopWorldShare& share) {
  if (view.piles == nullptr) {
    return;
  }
  if (auto piles = s.sync.piles.update(*view.piles, mapId)) {
    append(share.out, toEveryGuest(s.authority, *piles));
  }
}

// What moved of a map's figures since the first player came to it.
std::vector<coop::WorldEdit> movedOn(const CoopHostWorldState& s, std::string_view figuresMap) {
  return splitCoopEdits(s.roaming.mapEdits.of(figuresMap)).figures;
}

// A new load, a script's warp reset included, overtakes what the guest did on the last load.
bool enterShare(CoopHostWorldState& s, const CoopWorldView& view, CoopWorldShare& share) {
  const bool newMap = view.settled && s.sync.serial != view.mapSerial;
  if (!newMap) {
    return false;
  }
  s.sync.serial = view.mapSerial;
  s.sync.synced.clear();
  s.ledger.newMapLoad();
  CoopHostRoaming& roaming = s.roaming;
  if (s.authority.roam() == coop::CoopRoam::Free && view.mapId != roaming.hostMap) {
    // The host came to a map the guests stand on: what they moved there is in its field too.
    share.mapEdits = roaming.mapEdits.of(view.mapId);
    if (coopFiguresMap(view) != view.mapId) {
      share.mapEdits.append_range(movedOn(s, coopFiguresMap(view)));
    }
    share.arriving = true;
  } else {
    roaming.mapEdits.clear(view.mapId);
  }
  roaming.hostMap = view.mapId;
  return true;
}

// The host's own interactions: its game is the world, so they only need telling. Its own pick-ups
// and partner piles land before any claim is judged.
void shareOwnChanges(CoopHostWorldState& s, CoopWorldView& view, CoopWorldShare& share) {
  std::vector<coop::WorldEdit> own =
      s.sync.facts.changes(*view.story, view.shared, &share.ownFacts);
  CoopSplitEdits moved;
  if (view.settled) {
    moved = splitCoopEdits(view.mapEdits);
    own.append_range(moved.others);
    if (s.authority.roam() == coop::CoopRoam::Free) {
      s.roaming.mapEdits.record(view.mapId, moved.others);
      s.roaming.mapEdits.record(coopFiguresMap(view), moved.figures);
    }
  }
  tellChanges(s, view.mapId, own, share);
  tellChanges(s, coopFiguresMap(view), moved.figures, share);
  tellGround(s, view, share);
  tellPiles(s, view, view.mapId, share);
}

// The world's values again for a guest whose game holds values the world replaced since.
void retellOvertaken(CoopHostWorldState& s, const CoopWorldView& view, coop::PlayerId from,
                     const coop::WorldAsk& ask, std::span<const coop::WorldEdit> overtaken,
                     CoopWorldShare& share) {
  std::vector<coop::WorldEdit> world;
  for (const coop::WorldEdit& edit : overtaken) {
    if (auto now = CoopStoryBaseline::current(*view.story, edit)) {
      world.push_back(*now);
    }
  }
  core::logInfo("coop: player {}'s world ask {}: {} edits overtaken by newer changes", from,
                ask.ask, overtaken.size());
  tellChanges(s, view.mapId, world, share);
}

// Where a map's figures stand, to a guest that has just loaded it: as the host's field has them, or
// what moved there since the first of its players came.
void tellFigures(CoopHostWorldState& s, const CoopWorldView& view, coop::PlayerId to,
                 const std::string& mapId, CoopWorldShare& share) {
  std::vector<coop::WorldEdit> now;
  if (view.settled && view.figures != nullptr && mapId == coopFiguresMap(view)) {
    now = coopFiguresNow(*view.figures);
  } else {
    now = movedOn(s, mapId);
  }
  for (std::vector<coop::WorldEdit>& batch : coop::worldEditBatches(now)) {
    share.out.push_back(
        {.to = to, .message = coop::MapEdits{.mapId = mapId, .edits = std::move(batch)}});
  }
}

bool asksForFigures(const coop::WorldAsk& ask) {
  return ask.edits.size() == 1 && ask.edits.front().kind == coop::WorldEditKind::MapFiguresAsk;
}

// Whether a guest's edit would change the host's world.
bool wouldChange(const CoopHostWorldState& s, const CoopWorldView& view, coop::PlayerId from,
                 const std::string& mapId, const coop::WorldEdit& edit) {
  if (isCoopFact(edit)) {
    return CoopStoryBaseline::differs(*view.story, edit);
  }
  if (!isCoopFigureEdit(edit)) {
    return isCoopMapEdit(edit);
  }
  if (edit.kind == coop::WorldEditKind::MapFigure && coopRiddenByOther(s, from, mapId, edit.key)) {
    return false;
  }
  return view.figures != nullptr && mapId == coopFiguresMap(view)
             ? coopFigureMayMove(*view.figures, edit)
             : coopFigureMayMove(s.roaming.mapEdits.of(mapId), edit);
}

// One guest's ask: applied here when the ledger takes it, then sent to everyone.
bool takeWorldAsk(CoopHostWorldState& s, const CoopWorldView& view, coop::PlayerId from,
                  const coop::WorldAsk& ask, CoopWorldShare& share) {
  if (asksForFigures(ask)) {
    s.roaming.figuresMaps[ask.edits.front().key] = ask.mapId;
    tellFigures(s, view, from, ask.mapId, share);
    return false;
  }
  game::story::StoryState& story = *view.story;
  const auto changes = [&](const coop::WorldEdit& edit) {
    return wouldChange(s, view, from, ask.mapId, edit);
  };
  // A guest's ask is of figures or of the rest, never both.
  const std::string_view here =
      ask.edits.empty() ? std::string_view{view.mapId} : coopMapOf(view, ask.edits.front());
  coop::WorldLedger::Taken taken =
      s.ledger.accept(from, ask, view.settled ? here : std::string_view{},
                      s.authority.find(from) != nullptr, changes);
  if (taken.verdict != coop::AskVerdict::Accepted) {
    core::logDebug("coop: player {}'s world ask {} not taken: {}", from, ask.ask,
                   coop::askVerdictName(taken.verdict));
  }
  bool chestsMayChange = false;
  if (taken.change) {
    for (const coop::WorldEdit& edit : taken.change->edits) {
      if (isCoopFact(edit)) {
        chestsMayChange |= s.sync.facts.apply(story, edit, share.facts);
      } else if (isCoopMapEdit(edit) && view.settled &&
                 taken.change->mapId == coopMapOf(view, edit)) {
        share.mapEdits.push_back(edit);
      }
    }
    if (s.authority.roam() == coop::CoopRoam::Free) {
      s.roaming.mapEdits.record(taken.change->mapId, taken.change->edits);
    }
    if (taken.change->mapId != coopFiguresMap(view)) {
      keepCoopFigureEdits(view.figureStore, taken.change->mapId, taken.change->edits);
    }
    core::logInfo("coop: player {} changed the shared world ({} edits, revision {})", from,
                  taken.change->edits.size(), taken.change->revision);
    append(share.out, toEveryGuest(s.authority, *taken.change));
  }
  if (!taken.overtaken.empty()) {
    retellOvertaken(s, view, from, ask, taken.overtaken, share);
  }
  if (!taken.refused.empty()) {
    // A player's own facts never reach the world (the guest's game keeps them to itself).
    core::logDebug("coop: player {}'s world ask {}: {} edits of its own left out", from, ask.ask,
                   taken.refused.size());
  }
  return chestsMayChange;
}

// Whether a claim's item is still there; taking it off the world (and telling the guests) if so.
bool grant(CoopHostWorldState& s, CoopWorldView& view, coop::PlayerId from,
           const coop::ItemClaim& claim, CoopWorldShare& share, bool& chestsMayChange) {
  if (claim.kind == coop::ClaimKind::Chest) {
    // Taken: its trigger set, here and then on every game (the claimer's item notice gives it).
    const coop::WorldEdit taken{.kind = coop::WorldEditKind::Trigger, .key = claim.key, .value = 1};
    if (!coopShared(view.shared, taken) || !CoopStoryBaseline::differs(*view.story, taken) ||
        !s.sync.facts.apply(*view.story, taken, share.facts)) {
      return false;
    }
    chestsMayChange = true;
    tellChanges(s, view.mapId, std::span{&taken, 1}, share);
    return true;
  }
  if (s.authority.roam() == coop::CoopRoam::Free && claim.mapId != view.mapId) {
    // A map the host is not on: its lead's ground.
    return s.roaming.maps.grant(from, claim, share.out);
  }
  // Off the host's ground, for the next claim too: one taker per item.
  const auto slot = static_cast<std::size_t>(claim.key);
  const auto id = s.sync.ground.idAt(slot);
  if (view.items == nullptr || !view.settled || claim.mapId != view.mapId || !id ||
      *id != claim.id) {
    return false;
  }
  view.items->ground().remove(slot);
  tellGround(s, view, share);
  return true;
}

// The guests' claims, in the order they came: the first to claim an item still there gets it.
void takeClaims(CoopHostWorldState& s, CoopWorldView& view, CoopWorldShare& share,
                bool& chestsMayChange) {
  for (auto& [from, claim] : std::exchange(s.asks.claims, {})) {
    if (s.authority.find(from) == nullptr) {
      continue;
    }
    auto& last = s.asks.lastClaim[from];
    if (claim.claim <= last) {
      continue;
    }
    last = claim.claim;
    const bool granted = grant(s, view, from, claim, share, chestsMayChange);
    core::logInfo("coop: player {}'s claim {} on {} {} {}", from, claim.claim,
                  claim.kind == coop::ClaimKind::Chest ? "chest" : "ground slot", claim.key,
                  granted ? "granted" : "refused: taken first");
    share.out.push_back(
        {.to = from, .message = coop::ClaimAnswer{.claim = claim.claim, .granted = granted}});
  }
}

// A guest's pile ask: a pile left where it asked (moved aside when its tile is taken), or one
// scooped or eaten, answered.
void takePileAsk(CoopHostWorldState& s, CoopWorldView& view, coop::PlayerId from,
                 const coop::PileAsk& ask, CoopWorldShare& share) {
  const game::partner::Tile tile{.x = ask.x, .y = ask.y};
  if (ask.action == coop::PileAction::Leave) {
    if (view.piles != nullptr && view.random != nullptr) {
      const game::partner::Tile placed =
          view.piles->placeAt(ask.mapId, tile, ask.size, *view.random);
      core::logInfo("coop: player {}'s partner left a pile on {} at ({}, {})", from, ask.mapId,
                    placed.x, placed.y);
    }
  } else {
    const std::optional<std::int32_t> size =
        view.piles != nullptr ? view.piles->remove(ask.mapId, tile) : std::nullopt;
    core::logInfo("coop: player {} {} the pile on {} at ({}, {}): {}", from,
                  ask.action == coop::PileAction::Scoop ? "scoops" : "has its partner eat",
                  ask.mapId, tile.x, tile.y, size ? "granted" : "refused: gone");
    share.out.push_back({.to = from,
                         .message = coop::PileAnswer{.ask = ask.ask,
                                                     .granted = size.has_value(),
                                                     .size = size.value_or(0)}});
  }
  tellPiles(s, view, ask.mapId, share);
}

// A guest whose partner fights apart beat them in its own game.
void takeGoneNpcs(CoopHostWorldState& s, const CoopWorldView& view) {
  for (const coop::NpcsGone& gone : std::exchange(s.asks.gone, {})) {
    if (view.npcs == nullptr || !view.settled || gone.mapId != view.mapId) {
      continue;
    }
    for (const std::int16_t slot : gone.slots) {
      static_cast<void>(view.npcs->absences().takeOffUntilReload(static_cast<std::size_t>(slot),
                                                                 game::field::NpcAbsence::Beaten));
    }
  }
}

// In arrival order, each once.
void takePileAsks(CoopHostWorldState& s, CoopWorldView& view, CoopWorldShare& share) {
  for (auto& [from, ask] : std::exchange(s.asks.piles, {})) {
    if (s.authority.find(from) == nullptr) {
      continue;
    }
    auto& last = s.asks.lastPile[from];
    if (ask.ask <= last) {
      continue;
    }
    last = ask.ask;
    takePileAsk(s, view, from, ask, share);
  }
}

// The whole story to a guest that just joined, and to everyone on a new map.
void syncNewcomers(CoopHostWorldState& s, const CoopWorldView& view, bool newMap,
                   CoopWorldShare& share) {
  CoopHostSync& sync = s.sync;
  for (const coop::PlayerRecord& record : s.authority.players()) {
    if (record.id == coop::HostPlayerId || sync.synced.contains(record.id)) {
      continue;
    }
    sync.synced.insert(record.id);
    for (coop::WorldSync& part : storySync(s.ledger.revision(), *view.story)) {
      share.out.push_back({.to = record.id, .message = std::move(part)});
    }
    if (sync.ground.last() && !newMap) {
      // Joined on this map: what lies here now (a new map sends it below anyway).
      share.out.push_back({.to = record.id, .message = *sync.ground.last()});
    }
    if (view.piles == nullptr) {
      continue;
    }
    for (coop::PoopPiles& list : CoopPileTracker::sync(*view.piles, view.mapId)) {
      share.out.push_back({.to = record.id, .message = std::move(list)});
    }
  }
}

// Free roam: the map edit log follows who stands where, and a guest that comes to a map gets its
// live edits (MapEdits).
void shareMapEdits(CoopHostWorldState& s, const CoopWorldView& view, CoopWorldShare& share) {
  CoopHostRoaming& roaming = s.roaming;
  std::vector<std::string> occupied;
  if (!view.mapId.empty()) {
    occupied.push_back(view.mapId);
    occupied.push_back(coopFiguresMap(view));
  }
  for (const auto& [id, where] : roaming.whereabouts) {
    if (where.mapId.empty()) {
      continue;
    }
    occupied.push_back(where.mapId);
    if (const auto figures = roaming.figuresMaps.find(assets::figureKeyOf(where.mapId));
        figures != roaming.figuresMaps.end()) {
      occupied.push_back(figures->second);
    }
  }
  roaming.mapEdits.keepOnly(occupied);
  // A guest that comes to a map someone stands on gets what was moved there since its load.
  for (const auto& [id, where] : roaming.whereabouts) {
    std::string& sent = roaming.editsSentFor[id];
    if (where.away || where.mapId.empty() || sent == where.mapId) {
      continue;
    }
    sent = where.mapId;
    const std::vector<coop::WorldEdit> live = roaming.mapEdits.of(where.mapId);
    if (live.empty()) {
      continue;
    }
    for (std::vector<coop::WorldEdit>& batch : coop::worldEditBatches(live)) {
      core::logInfo("coop: player {} came to {}: {} live edits there", id, where.mapId,
                    batch.size());
      share.out.push_back(
          {.to = id, .message = coop::MapEdits{.mapId = where.mapId, .edits = std::move(batch)}});
    }
  }
}

// Free roam: the map edits and the leads' relays, and a guest that comes back to the host's map
// gets its ground again (its game kept only the list of the map it stood on).
void shareRoam(CoopHostWorldState& s, const CoopWorldView& view, CoopWorldShare& share) {
  shareMapEdits(s, view, share);
  CoopHostRoaming& roaming = s.roaming;
  roaming.maps.share(share.out);
  const auto& last = s.sync.ground.last();
  for (const auto& [id, where] : roaming.whereabouts) {
    std::string& sent = roaming.groundSentFor[id];
    if (where.mapId == sent) {
      continue;
    }
    sent = where.mapId;
    if (where.mapId == view.mapId && last && last->mapId == view.mapId) {
      share.out.push_back({.to = id, .message = *last});
    }
  }
}

} // namespace

CoopWorldShare shareHostWorld(CoopHostWorldState& s, CoopWorldView& view) {
  CoopWorldShare share;
  if (view.story == nullptr) {
    return share;
  }
  game::story::StoryState& story = *view.story;
  s.ledger.setScope(view.shared);
  s.roaming.hostFiguresMap = coopFiguresMap(view);
  if (!s.sync.facts.ready()) {
    s.sync.facts.reset(story);
  }
  const bool newMap = enterShare(s, view, share);
  shareOwnChanges(s, view, share);
  // The guests' asks, in the order they came.
  bool chestsMayChange = false;
  for (auto& [from, ask] : std::exchange(s.asks.world, {})) {
    chestsMayChange |= takeWorldAsk(s, view, from, ask, share);
  }
  takeClaims(s, view, share, chestsMayChange);
  if (chestsMayChange && view.items != nullptr) {
    (void)followChestTriggers(*view.items, story);
  }
  takePileAsks(s, view, share);
  takeGoneNpcs(s, view);
  syncNewcomers(s, view, newMap, share);
  tellGround(s, view, share);
  if (s.authority.roam() == coop::CoopRoam::Free) {
    shareRoam(s, view, share);
  }
  return share;
}

} // namespace dwe::app
