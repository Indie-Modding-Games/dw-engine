// A guest's share of the world's interactions (#357): its own changes asked of the host, the host's
// changes and syncs applied once each, the item notice's claim, the poop piles, and in free roam
// the ground and NPCs of the map it leads.
#include <CoreLog.hpp>

#include <initializer_list>
#include <span>
#include <utility>
#include <variant>

#include "coop/world/CoopFigures.hpp"
#include "coop/world/CoopGuestWorldState.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

void toHost(CoopWorldShare& share, coop::Message message) {
  share.out.push_back({.to = coop::HostPlayerId, .message = std::move(message)});
}

// Sends the notice's take to the host (an item of this game's own ground is granted at once).
void claim(CoopGuestWorldState& s, const CoopWorldView& view, CoopWorldShare& share) {
  FieldItemClaim& asked = *view.claim;
  coop::ItemClaim claim{.claim = 0,
                        .kind = asked.chest ? coop::ClaimKind::Chest : coop::ClaimKind::GroundItem,
                        .key = static_cast<std::int32_t>(asked.index),
                        .id = 0,
                        .mapId = view.mapId};
  if (asked.chest) {
    const auto chests = view.items != nullptr
                            ? view.items->chests().slots()
                            : std::span<const std::optional<game::field::Chest>>{};
    if (asked.index >= chests.size() || !chests[asked.index] || view.mapId.empty()) {
      asked.state = FieldItemClaim::State::Refused;
      return;
    }
    claim.key = chests[asked.index]->trigger;
  } else if (const auto id = s.world.ground.idAt(view, asked.index); id && !view.mapId.empty()) {
    claim.id = *id;
  } else if (const auto own = s.lead.ground.idAt(asked.index); s.lead.leading && own) {
    // The ground of the map it leads: the others see it, so the host says who takes it.
    claim.id = *own;
  } else {
    // This game's own ground (off the host's map): no one else sees the item to take it.
    asked.state = FieldItemClaim::State::Granted;
    return;
  }
  claim.claim = ++s.world.claims;
  asked.number = claim.claim;
  asked.state = FieldItemClaim::State::Sent;
  toHost(share, std::move(claim));
}

void askPiles(CoopGuestWorldState& s, FieldPileShare& mine, CoopWorldShare& share) {
  for (const game::partner::PoopPile& pile : std::exchange(mine.left, {})) {
    toHost(share, coop::PileAsk{.ask = ++s.world.pileAsks,
                                .action = coop::PileAction::Leave,
                                .mapId = pile.map,
                                .x = coopWireTile(pile.tile.x),
                                .y = coopWireTile(pile.tile.y),
                                .size = pile.size});
  }
  for (auto [take, action] : {std::pair{&mine.eat, coop::PileAction::Eat},
                              std::pair{&mine.scoop, coop::PileAction::Scoop}}) {
    if (take->state != FieldPileShare::Eat::State::Asked) {
      continue;
    }
    take->number = ++s.world.pileAsks;
    take->state = FieldPileShare::Eat::State::Sent;
    toHost(share, coop::PileAsk{.ask = take->number,
                                .action = action,
                                .mapId = take->mapId,
                                .x = coopWireTile(take->tile.x),
                                .y = coopWireTile(take->tile.y),
                                .size = 0});
  }
}

void answerPiles(FieldPileShare& mine, const coop::PileAnswer& answer) {
  for (FieldPileShare::Eat* take : {&mine.eat, &mine.scoop}) {
    if (take->state == FieldPileShare::Eat::State::Sent && take->number == answer.ask) {
      take->state = answer.granted ? FieldPileShare::Eat::State::Granted
                                   : FieldPileShare::Eat::State::Refused;
      take->size = answer.size;
    }
  }
}

void sharePiles(CoopGuestWorldState& s, CoopWorldView& view, CoopWorldShare& share) {
  if (view.pileShare != nullptr) {
    askPiles(s, *view.pileShare, share);
  }
  for (const coop::PoopPiles& list : std::exchange(s.inbox.piles, {})) {
    if (view.piles != nullptr) {
      applyPileList(*view.piles, list);
    }
  }
  for (const coop::PileAnswer& answer : std::exchange(s.inbox.pileAnswers, {})) {
    if (view.pileShare != nullptr) {
      answerPiles(*view.pileShare, answer);
    }
  }
}

void takeMapEdit(CoopGuestWorldState& s, const CoopWorldView& view, const coop::WorldEdit& edit,
                 CoopWorldShare& share) {
  if (view.settled) {
    share.mapEdits.push_back(edit);
  } else {
    // This game is loading that map again: the edits wait for its load to end.
    s.world.heldMap = view.mapId;
    s.world.heldEdits.push_back(edit);
  }
}

// Free roam: the lead's own ground for the host (and the items the host gave the others).
void shareLeadGround(CoopGuestWorldState& s, CoopWorldView& view, CoopWorldShare& share) {
  CoopGuestLead& lead = s.lead;
  const bool leading = rosterLeads(s, view.mapId);
  if (leading != lead.leading) {
    lead.leading = leading;
    lead.ground = {};
    if (leading) {
      core::logInfo("coop: this player leads {}: its NPCs and ground are the others' there",
                    view.mapId);
    }
  }
  if (!lead.leading || !view.settled || view.items == nullptr) {
    if (view.settled) {
      s.inbox.groundTaken.clear();
    }
    return;
  }
  for (const coop::GroundTaken& taken : std::exchange(s.inbox.groundTaken, {})) {
    const auto slot = static_cast<std::size_t>(taken.slot);
    if (taken.mapId == view.mapId && lead.ground.idAt(slot) == taken.id) {
      view.items->ground().remove(slot);
    }
  }
  if (auto ground = lead.ground.update(view)) {
    toHost(share, std::move(*ground));
  }
}

// The NPCs the others' battles took off this map.
void takeGoneNpcs(CoopGuestWorldState& s, CoopWorldView& view) {
  for (const coop::NpcsGone& gone : std::exchange(s.inbox.gone, {})) {
    if (gone.mapId != view.mapId) {
      continue;
    }
    for (const std::int16_t slot : gone.slots) {
      s.lead.goneKnown.insert(slot);
      static_cast<void>(view.npcs->absences().takeOffUntilReload(static_cast<std::size_t>(slot)));
    }
  }
}

// The NPCs the others' battles took off this map and the ones this game's took off for them.
void shareGoneNpcs(CoopGuestWorldState& s, CoopWorldView& view, CoopWorldShare& share) {
  if (view.npcs == nullptr || !view.settled) {
    return;
  }
  CoopGuestLead& lead = s.lead;
  if (lead.goneSerial != view.mapSerial) {
    lead.goneSerial = view.mapSerial;
    lead.goneKnown.clear();
    lead.fought.clear();
  }
  takeGoneNpcs(s, view);
  // This game's battles on a map the host is not on: the others there take those NPCs off too.
  const bool tell = !rosterHostOn(s, view.mapId);
  coop::NpcsGone news{.mapId = view.mapId, .slots = {}};
  for (const std::size_t slot : view.npcs->absences().goneUntilReload()) {
    if (!std::in_range<std::int16_t>(slot) ||
        !lead.fought.contains(static_cast<std::int16_t>(slot)) ||
        !lead.goneKnown.insert(static_cast<std::int16_t>(slot)).second || !tell) {
      continue;
    }
    news.slots.push_back(static_cast<std::int16_t>(slot));
    if (news.slots.size() == coop::MaxGoneNpcs) {
      toHost(share, std::exchange(news, {.mapId = view.mapId, .slots = {}}));
    }
  }
  if (!news.slots.empty()) {
    toHost(share, std::move(news));
  }
}

void askHost(CoopGuestWorldState& s, const std::string& mapId,
             std::span<const coop::WorldEdit> edits, CoopWorldShare& share) {
  for (coop::WorldAsk& ask : s.world.replica.ask(mapId, edits)) {
    toHost(share, std::move(ask));
  }
}

// What this game changed: its own news, asked of the host.
void askOwnChanges(CoopGuestWorldState& s, CoopWorldView& view, CoopWorldShare& share) {
  std::vector<coop::WorldEdit> mine =
      s.world.facts.changes(*view.story, view.shared, &share.ownFacts);
  if (view.settled) {
    mine.insert(mine.end(), view.mapEdits.begin(), view.mapEdits.end());
  }
  if (!view.mapId.empty()) {
    const CoopSplitEdits split = splitCoopEdits(mine);
    askHost(s, view.mapId, split.others, share);
    askHost(s, coopFiguresMap(view), split.figures, share);
  }
}

// A map with figures just loaded: the host says where they stand.
void askFigures(CoopGuestWorldState& s, const CoopWorldView& view, CoopWorldShare& share) {
  if (!view.settled || view.mapId.empty() || s.world.figuresSerial == view.mapSerial) {
    return;
  }
  s.world.figuresSerial = view.mapSerial;
  if (view.figures == nullptr || view.figures->all().empty()) {
    return;
  }
  const coop::WorldEdit where = coopFiguresAsk(view.mapId);
  askHost(s, coopFiguresMap(view), std::span{&where, 1}, share);
}

// One of the host's changes; returns whether a chest may have changed.
bool takeChange(CoopGuestWorldState& s, CoopWorldView& view, const coop::WorldChange& change,
                CoopWorldShare& share) {
  bool chestsMayChange = false;
  if (!s.world.replica.take(change)) {
    return chestsMayChange;
  }
  for (const coop::WorldEdit& edit : change.edits) {
    if (isCoopFact(edit)) {
      if (coopShared(view.shared, edit)) {
        chestsMayChange |= s.world.facts.apply(*view.story, edit, share.facts);
      }
    } else if (isCoopMapEdit(edit) && change.mapId == coopMapOf(view, edit) &&
               (change.origin != s.self || isCoopFigureEdit(edit))) {
      takeMapEdit(s, view, edit, share);
    }
  }
  if (change.mapId != coopFiguresMap(view)) {
    keepCoopFigureEdits(view.figureStore, change.mapId, change.edits);
  }
  return chestsMayChange;
}

bool takeSync(CoopGuestWorldState& s, CoopWorldView& view, const coop::WorldSync& sync,
              CoopWorldShare& share) {
  if (!s.world.replica.take(sync)) {
    return false;
  }
  applyStorySync(*view.story, s.world.facts, sync, view.shared, share.facts);
  if (sync.part + 1 == sync.parts) {
    core::logInfo("coop: the shared world is at the host's revision {}", sync.revision);
  }
  return true;
}

// The host's changes, each once and in order; returns whether a chest may have changed.
bool takeHostChanges(CoopGuestWorldState& s, CoopWorldView& view, CoopWorldShare& share) {
  bool chestsMayChange = false;
  for (const coop::Message& message : std::exchange(s.inbox.world, {})) {
    if (const auto* change = std::get_if<coop::WorldChange>(&message)) {
      chestsMayChange |= takeChange(s, view, *change, share);
    } else if (const auto* edits = std::get_if<coop::MapEdits>(&message)) {
      for (const coop::WorldEdit& edit : edits->edits) {
        if (edits->mapId == coopMapOf(view, edit)) {
          share.arriving = true;
          takeMapEdit(s, view, edit, share);
        }
      }
    } else if (const auto* sync = std::get_if<coop::WorldSync>(&message)) {
      chestsMayChange |= takeSync(s, view, *sync, share);
    }
  }
  return chestsMayChange;
}

void releaseHeldEdits(CoopGuestWorldState& s, const CoopWorldView& view, CoopWorldShare& share) {
  if (!view.settled || s.world.heldEdits.empty()) {
    return;
  }
  if (s.world.heldMap == view.mapId) {
    share.mapEdits.insert(share.mapEdits.begin(), s.world.heldEdits.begin(),
                          s.world.heldEdits.end());
    share.arriving = true;
  }
  s.world.heldEdits.clear();
}

// The host's word on this game's claim, once the changes it made are in.
void answerClaims(CoopGuestWorldState& s, const CoopWorldView& view) {
  for (const coop::ClaimAnswer& answer : std::exchange(s.inbox.answers, {})) {
    if (view.claim != nullptr && view.claim->state == FieldItemClaim::State::Sent &&
        view.claim->number == answer.claim) {
      view.claim->state =
          answer.granted ? FieldItemClaim::State::Granted : FieldItemClaim::State::Refused;
    }
  }
}

} // namespace

CoopWorldShare shareGuestWorld(CoopGuestWorldState& s, CoopWorldView& view) {
  CoopWorldShare share;
  if (view.story == nullptr) {
    return share;
  }
  game::story::StoryState& story = *view.story;
  if (!s.world.facts.ready()) {
    s.world.facts.reset(story);
  }
  askOwnChanges(s, view, share);
  askFigures(s, view, share);
  shareLeadGround(s, view, share);
  if (view.claim != nullptr && view.claim->state == FieldItemClaim::State::Asked) {
    claim(s, view, share);
  }
  const bool chestsMayChange = takeHostChanges(s, view, share);
  releaseHeldEdits(s, view, share);
  if (chestsMayChange && view.items != nullptr) {
    (void)followChestTriggers(*view.items, story);
  }
  s.world.ground.show(view, s.lead.leading);
  shareGoneNpcs(s, view, share);
  sharePiles(s, view, share);
  answerClaims(s, view);
  return share;
}

} // namespace dwe::app
