#include "coop/world/CoopWorldState.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <span>
#include <utility>
#include <variant>

#include "coop/world/CoopFigures.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

// The ground's items as the wire names them (ids still 0).
std::vector<coop::GroundEntry> groundEntries(const CoopWorldView& view) {
  std::vector<coop::GroundEntry> entries;
  if (view.items == nullptr || view.itemTable == nullptr) {
    return entries;
  }
  const auto ground = view.items->ground().slots();
  for (std::size_t slot = 0; slot < ground.size() && entries.size() < coop::MaxGroundEntries;
       ++slot) {
    const auto& item = ground[slot];
    if (!item) {
      continue;
    }
    const std::string& id = view.itemTable->at(item->item).id;
    if (id.empty() || id.size() > coop::MaxGroundItemId) {
      continue;
    }
    entries.push_back({.id = 0,
                       .slot = static_cast<std::uint8_t>(slot),
                       .item = id,
                       .column = static_cast<std::int16_t>(item->cell.column),
                       .row = static_cast<std::int16_t>(item->cell.row),
                       .x = coopWireCoordinate(item->position.x),
                       .y = coopWireCoordinate(item->position.y),
                       .z = coopWireCoordinate(item->position.z)});
  }
  return entries;
}

bool samePlace(const coop::GroundEntry& a, const coop::GroundEntry& b) {
  return a.slot == b.slot && a.item == b.item && a.column == b.column && a.row == b.row &&
         a.x == b.x && a.y == b.y && a.z == b.z;
}

} // namespace

bool isCoopFact(const coop::WorldEdit& edit) {
  return edit.kind == coop::WorldEditKind::Trigger || edit.kind == coop::WorldEditKind::Variable;
}

bool isCoopMapEdit(const coop::WorldEdit& edit) {
  return edit.kind == coop::WorldEditKind::MapObject ||
         edit.kind == coop::WorldEditKind::MapBlock || isCoopFigureEdit(edit);
}

bool coopShared(const coop::WorldScope& shared, const coop::WorldEdit& edit) {
  return !shared || shared(edit);
}

std::int16_t coopWireTile(std::int32_t value) {
  return static_cast<std::int16_t>(std::clamp<std::int32_t>(
      value, std::numeric_limits<std::int16_t>::min(), std::numeric_limits<std::int16_t>::max()));
}

coop::PoopPiles pileList(const game::partner::PoopPiles& piles, std::string_view map) {
  coop::PoopPiles list{.mapId = std::string{map}, .restart = false, .piles = {}};
  for (const game::partner::PoopPile& pile : piles.onMap(map)) {
    if (list.piles.size() == coop::MaxMapPiles) {
      break;
    }
    list.piles.push_back(
        {.x = coopWireTile(pile.tile.x), .y = coopWireTile(pile.tile.y), .size = pile.size});
  }
  return list;
}

void applyPileList(game::partner::PoopPiles& piles, const coop::PoopPiles& list) {
  if (list.restart) {
    piles.restore({}, piles.cursor());
  }
  if (list.mapId.empty()) {
    return;
  }
  std::vector<game::partner::PoopPile> host;
  for (const coop::PileEntry& entry : list.piles) {
    host.push_back({.map = list.mapId, .tile = {.x = entry.x, .y = entry.y}, .size = entry.size});
  }
  piles.replaceMap(list.mapId, host);
}

std::optional<coop::PoopPiles> CoopPileTracker::update(const game::partner::PoopPiles& piles,
                                                       std::string_view map) {
  if (map.empty()) {
    return std::nullopt;
  }
  coop::PoopPiles list = pileList(piles, map);
  const auto sent = sent_.find(map);
  const bool same = sent != sent_.end() ? sent->second == list.piles : list.piles.empty();
  if (same) {
    return std::nullopt;
  }
  sent_[std::string{map}] = list.piles;
  return list;
}

std::vector<coop::PoopPiles> CoopPileTracker::sync(const game::partner::PoopPiles& piles,
                                                   std::string_view hostMap) {
  std::vector<coop::PoopPiles> lists;
  coop::PoopPiles first = pileList(piles, hostMap);
  first.restart = true;
  lists.push_back(std::move(first));
  std::vector<std::string_view> maps;
  for (const game::partner::PoopPile& pile : piles.slots()) {
    if (pile.size != 0 && pile.map != hostMap && !pile.map.empty() &&
        pile.map.size() <= coop::MaxPileMapText && !std::ranges::contains(maps, pile.map)) {
      maps.emplace_back(pile.map);
    }
  }
  for (const std::string_view map : maps) {
    lists.push_back(pileList(piles, map));
  }
  return lists;
}

void CoopStoryBaseline::reset(const game::story::StoryState& state) {
  triggers_.assign(static_cast<std::size_t>(state.triggerCount()), false);
  for (std::int32_t i = 0; i < state.triggerCount(); ++i) {
    triggers_[static_cast<std::size_t>(i)] = state.trigger(i).value_or(false);
  }
  variables_.assign(static_cast<std::size_t>(state.variableCount()), 0);
  for (std::int32_t i = 0; i < state.variableCount(); ++i) {
    variables_[static_cast<std::size_t>(i)] = state.variable(i).value_or(0);
  }
  ready_ = true;
}

std::vector<coop::WorldEdit> CoopStoryBaseline::changes(const game::story::StoryState& state,
                                                        const coop::WorldScope& shared,
                                                        std::vector<CoopFactChange>* changed) {
  std::vector<coop::WorldEdit> edits;
  if (!ready_ || std::cmp_not_equal(triggers_.size(), state.triggerCount()) ||
      std::cmp_not_equal(variables_.size(), state.variableCount())) {
    // A new capacity (rules read again): what it holds now is the agreed state.
    reset(state);
    return edits;
  }
  for (std::int32_t i = 0; i < state.triggerCount(); ++i) {
    const bool now = state.trigger(i).value_or(false);
    if (now == triggers_[static_cast<std::size_t>(i)]) {
      continue;
    }
    triggers_[static_cast<std::size_t>(i)] = now;
    const coop::WorldEdit edit{
        .kind = coop::WorldEditKind::Trigger, .key = i, .value = now ? 1 : 0};
    if (coopShared(shared, edit)) {
      edits.push_back(edit);
      if (changed != nullptr) {
        changed->push_back({.edit = edit, .previous = now ? 0 : 1});
      }
    }
  }
  for (std::int32_t i = 0; i < state.variableCount(); ++i) {
    const std::int32_t now = state.variable(i).value_or(0);
    const std::int32_t was = variables_[static_cast<std::size_t>(i)];
    if (now == was) {
      continue;
    }
    variables_[static_cast<std::size_t>(i)] = now;
    const coop::WorldEdit edit{.kind = coop::WorldEditKind::Variable, .key = i, .value = now};
    if (coopShared(shared, edit)) {
      edits.push_back(edit);
      if (changed != nullptr) {
        changed->push_back({.edit = edit, .previous = was});
      }
    }
  }
  return edits;
}

bool CoopStoryBaseline::differs(const game::story::StoryState& state, const coop::WorldEdit& edit) {
  const auto now = current(state, edit);
  return now && now->value != edit.value;
}

std::optional<coop::WorldEdit> CoopStoryBaseline::current(const game::story::StoryState& state,
                                                          const coop::WorldEdit& edit) {
  if (edit.kind == coop::WorldEditKind::Trigger) {
    if (const auto set = state.trigger(edit.key)) {
      return coop::WorldEdit{.kind = edit.kind, .key = edit.key, .value = *set ? 1 : 0};
    }
  } else if (edit.kind == coop::WorldEditKind::Variable) {
    if (const auto value = state.variable(edit.key)) {
      return coop::WorldEdit{.kind = edit.kind, .key = edit.key, .value = *value};
    }
  }
  return std::nullopt;
}

bool CoopStoryBaseline::apply(game::story::StoryState& state, const coop::WorldEdit& edit) {
  if (!differs(state, edit)) {
    return false;
  }
  const auto key = static_cast<std::size_t>(edit.key);
  if (edit.kind == coop::WorldEditKind::Trigger) {
    if (!state.setTrigger(edit.key, edit.value != 0)) {
      return false;
    }
    if (key < triggers_.size()) {
      triggers_[key] = edit.value != 0;
    }
  } else {
    if (!state.setVariable(edit.key, edit.value)) {
      return false;
    }
    if (key < variables_.size()) {
      variables_[key] = edit.value;
    }
  }
  return true;
}

bool CoopStoryBaseline::apply(game::story::StoryState& state, const coop::WorldEdit& edit,
                              std::vector<CoopFactChange>& changed) {
  const auto before = current(state, edit);
  if (!before || !apply(state, edit)) {
    return false;
  }
  changed.push_back({.edit = edit, .previous = before->value});
  return true;
}

std::vector<coop::WorldSync> storySync(std::uint32_t revision,
                                       const game::story::StoryState& state) {
  std::vector<bool> triggers(static_cast<std::size_t>(state.triggerCount()));
  for (std::int32_t i = 0; i < state.triggerCount(); ++i) {
    triggers[static_cast<std::size_t>(i)] = state.trigger(i).value_or(false);
  }
  std::vector<std::int32_t> variables(static_cast<std::size_t>(state.variableCount()));
  for (std::int32_t i = 0; i < state.variableCount(); ++i) {
    variables[static_cast<std::size_t>(i)] = state.variable(i).value_or(0);
  }
  return coop::worldSyncParts(revision, triggers, variables);
}

void applyStorySync(game::story::StoryState& state, CoopStoryBaseline& baseline,
                    const coop::WorldSync& sync, const coop::WorldScope& shared,
                    std::vector<CoopFactChange>& changed) {
  const auto applyShared = [&](const coop::WorldEdit& edit) {
    if (coopShared(shared, edit)) {
      (void)baseline.apply(state, edit, changed);
    }
  };
  for (std::size_t i = 0; i < sync.triggers.size(); ++i) {
    applyShared({.kind = coop::WorldEditKind::Trigger,
                 .key = sync.firstTrigger + static_cast<std::int32_t>(i),
                 .value = sync.triggers[i] ? 1 : 0});
  }
  for (std::size_t i = 0; i < sync.variables.size(); ++i) {
    applyShared({.kind = coop::WorldEditKind::Variable,
                 .key = sync.firstVariable + static_cast<std::int32_t>(i),
                 .value = sync.variables[i]});
  }
}

std::size_t followChestTriggers(game::field::FieldItems& items,
                                const game::story::StoryState& state) {
  std::size_t changed = 0;
  const auto chests = items.chests().slots();
  for (std::size_t slot = 0; slot < chests.size(); ++slot) {
    if (chests[slot] && !chests[slot]->taken &&
        state.trigger(chests[slot]->trigger).value_or(false) &&
        items.chests().takenElsewhere(slot)) {
      core::logDebug("coop: chest {} taken by another player (trigger {})", slot,
                     chests[slot]->trigger);
      ++changed;
    }
  }
  return changed;
}

std::optional<coop::GroundItems> CoopGroundTracker::update(const CoopWorldView& view) {
  if (view.mapId.empty() || !view.settled) {
    return std::nullopt;
  }
  std::vector<coop::GroundEntry> entries = groundEntries(view);
  const bool sameLoad = last_ && last_->mapId == view.mapId && last_->mapSerial == view.mapSerial;
  for (coop::GroundEntry& entry : entries) {
    const coop::GroundEntry* before = nullptr;
    if (sameLoad) {
      const auto found = std::ranges::find(last_->items, entry.slot, &coop::GroundEntry::slot);
      if (found != last_->items.end() && samePlace(*found, entry)) {
        before = &*found;
      }
    }
    entry.id = before != nullptr ? before->id : nextId_++;
  }
  if (sameLoad && entries == last_->items) {
    return std::nullopt;
  }
  last_ = coop::GroundItems{.mapId = view.mapId, .mapSerial = view.mapSerial, .items = entries};
  return last_;
}

std::optional<std::uint32_t> CoopGroundTracker::idAt(std::size_t slot) const {
  if (!last_) {
    return std::nullopt;
  }
  const auto found = std::ranges::find(last_->items, slot, [](const coop::GroundEntry& entry) {
    return static_cast<std::size_t>(entry.slot);
  });
  return found != last_->items.end() ? std::optional{found->id} : std::nullopt;
}

std::optional<std::uint32_t> CoopGroundMirror::idAt(const CoopWorldView& view,
                                                    std::size_t slot) const {
  if (!shownSerial_ || *shownSerial_ != view.mapSerial || slot >= shown_.size() ||
      shown_[slot] == 0) {
    return std::nullopt;
  }
  return shown_[slot];
}

void CoopGroundMirror::receive(coop::GroundItems ground) {
  // The list of the map this game stands on and the newest other one (the host's next map).
  std::erase_if(lists_, [&](const auto& list) {
    return list.first != ground.mapId && list.first != standsOn_;
  });
  std::string mapId = ground.mapId;
  lists_.insert_or_assign(std::move(mapId), std::move(ground));
}

void CoopGroundMirror::show(CoopWorldView& view, bool own) {
  if (view.settled && standsOn_ != view.mapId) {
    // The map left: its list is told again on coming back.
    lists_.erase(standsOn_);
    standsOn_ = view.mapId;
  }
  const auto list = lists_.find(view.mapId);
  if (view.items == nullptr || view.itemTable == nullptr || list == lists_.end() || !view.settled ||
      own) {
    // No list of this map (or between maps): the ground is this game's own.
    shown_.clear();
    shownSerial_.reset();
    return;
  }
  std::vector<std::optional<game::field::GroundItem>> ground;
  std::vector<std::uint32_t> shown;
  for (const coop::GroundEntry& entry : list->second.items) {
    const auto handle = view.itemTable->handleOf(entry.item);
    if (!handle) {
      continue;
    }
    if (ground.size() <= entry.slot) {
      ground.resize(entry.slot + 1U);
      shown.resize(entry.slot + 1U, 0);
    }
    ground[entry.slot] = game::field::GroundItem{.item = *handle,
                                                 .cell = {.column = entry.column, .row = entry.row},
                                                 .position = {static_cast<float>(entry.x),
                                                              static_cast<float>(entry.y),
                                                              static_cast<float>(entry.z)}};
    shown[entry.slot] = entry.id;
  }
  const auto now = view.items->ground().slots();
  if (ground.size() < now.size()) {
    ground.resize(now.size());
  }
  const bool same = std::ranges::equal(
      now, ground,
      [](const std::optional<game::field::GroundItem>& a,
         const std::optional<game::field::GroundItem>& b) {
        return a.has_value() == b.has_value() &&
               (!a || (a->item == b->item && a->cell == b->cell && a->position == b->position));
      });
  if (!same) {
    view.items->ground().replace(ground);
  }
  shown_ = std::move(shown);
  shownSerial_ = view.mapSerial;
}

std::int32_t coopWireCoordinate(float value) {
  const float bounded =
      std::clamp(std::isfinite(value) ? value : 0.0F, -static_cast<float>(coop::MaxWorldCoordinate),
                 static_cast<float>(coop::MaxWorldCoordinate));
  return static_cast<std::int32_t>(std::lround(bounded));
}

} // namespace dwe::app
