#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FishingAdapter.hpp>
#include <GameSession.hpp>

#include <algorithm>
#include <string>
#include <utility>

#include "fishing_messages.hpp"

namespace dwe::session {

namespace {

using game::fishing::FishingEvent;
using game::fishing::FishingEventKind;

constexpr char ShoreByY = 'y';

std::optional<std::int32_t> numberOf(const assets::ItemTable& items, std::string_view id) {
  if (id.empty()) {
    return std::nullopt;
  }
  const assets::ItemEntry* entry = items.find(id);
  if (entry == nullptr) {
    core::logWarning("{}", core::formatMessage(fishing_messages::UnknownItem, id));
    return std::nullopt;
  }
  return entry->index;
}

std::optional<game::fishing::FishingTables>
resolveTables(const std::optional<assets::FishingTable>& table, const assets::ItemTable& items) {
  if (!table || table->kinds.empty()) {
    core::logWarning("{}", fishing_messages::NoKinds);
    return std::nullopt;
  }
  game::fishing::FishingTables tables{.kinds = {},
                                      .seaSerpent = {},
                                      .firstBait = table->firstBait,
                                      .biteChances = table->biteChances,
                                      .junk = {}};
  for (const assets::FishingKindEntry& kind : table->kinds) {
    // The kinds give their item by its original number (FISH_tickRod: kind + 0x3E).
    const assets::ItemEntry* item = items.findByOriginalIndex(kind.item);
    if (item == nullptr) {
      core::logWarning("{}", core::formatMessage(fishing_messages::UnknownItemNumber, kind.item));
    }
    tables.kinds.push_back({.item = item != nullptr ? item->index : kind.item,
                            .size = {.min = kind.sizeMin, .max = kind.sizeMax},
                            .moveDelay = {.min = kind.moveDelayMin, .max = kind.moveDelayMax},
                            .attractedBy = numberOf(items, kind.bait)});
  }
  tables.seaSerpent = tables.kinds.back();
  tables.kinds.pop_back();
  for (const assets::FishingJunk& junk : table->junk) {
    if (const std::optional<std::int32_t> item = numberOf(items, junk.item)) {
      tables.junk.push_back({.item = *item, .upTo = junk.threshold});
    }
  }
  return tables;
}

std::optional<game::fishing::FishingPlace>
resolvePlace(const std::optional<assets::FishingTable>& table, const assets::FishingMapEntry& map) {
  if (!table || !map.shoreline || *map.shoreline >= table->shorelines.size()) {
    core::logWarning("{}", core::formatMessage(fishing_messages::NoShoreline, map.map));
    return std::nullopt;
  }
  const assets::FishingShoreline& line = table->shorelines[*map.shoreline];
  game::fishing::FishingPlace place{.castRange = map.castRange,
                                    .splash = map.splash,
                                    .seaSerpentTimes = map.seaSerpentTimes,
                                    .shoreline = {.axis = line.axis == ShoreByY
                                                              ? game::fishing::Shoreline::Axis::Y
                                                              : game::fishing::Shoreline::Axis::X,
                                                  .points = line.points},
                                    .spots = {},
                                    .seaSerpentPath = map.seaSerpentPath,
                                    .spriteImage = map.image,
                                    .spriteScale = map.scale,
                                    .fishScaleSmall = map.fishScaleSmall,
                                    .fishScaleLarge = map.fishScaleLarge};
  for (const assets::FishingSpotEntry& spot : map.spots) {
    place.spots.push_back({.weight = spot.weight, .points = spot.points});
  }
  return place;
}

} // namespace

FishingAdapter::FishingAdapter(InventoryAdapter& inventory, StoryAdapter& story,
                               std::optional<assets::FishingTable> table)
    : tackle_{&inventory, &story}, table_{std::move(table)} {}

ruleset::SectionChecks FishingAdapter::sectionChecks() const {
  return {{std::string{game::fishing::FishingSectionName},
           [](const ruleset::Section& section) -> core::Result<void> {
             auto rules = game::fishing::parseFishingRules(section);
             if (!rules) {
               return std::unexpected{rules.error()};
             }
             return {};
           }}};
}

core::Result<void> FishingAdapter::readRules(const ruleset::Ruleset& rules) {
  const ruleset::Section* section = rules.section(game::fishing::FishingSectionName);
  if (section == nullptr || !table_) {
    core::logDebug("{}", fishing_messages::NoFishing);
    rules_.reset();
    fishing_.reset();
    return {};
  }
  auto read = game::fishing::parseFishingRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  rules_ = *read;
  // The water of the map comes back with the new rules on the next map.
  fishing_.reset();
  return {};
}

void FishingAdapter::enterMap(std::string_view mapId) {
  // FISH_deinitialize: the last map's water goes with its rod, fish, ripples and marks.
  fishing_.reset();
  if (!rules_ || !table_) {
    return;
  }
  const assets::FishingMapEntry* map = table_->findMap(mapId);
  if (map == nullptr) {
    return;
  }
  std::optional<game::fishing::FishingTables> tables = resolveTables(table_, tackle_.items());
  std::optional<game::fishing::FishingPlace> place = resolvePlace(table_, *map);
  if (!tables || !place) {
    return;
  }
  fishing_.emplace(*rules_, std::move(*tables), std::move(*place));
  map_ = map;
  core::logDebug("[port:fishing] checkFishingMap (main/fish.c:116): water on '{}'", mapId);
}

FishingAvailability FishingAdapter::availability() const {
  if (!fishing_ || fishing_->disabled()) {
    return FishingAvailability::None;
  }
  if (!tackle_.bestRod() || tackle_.baits().empty()) {
    return FishingAvailability::Unready;
  }
  return FishingAvailability::Ready;
}

void FishingAdapter::leaveWater() {
  if (fishing_) {
    fishing_.reset();
    core::logDebug("[port:fishing] deinitializeFishing (main/fish.c:109): the map's water is gone");
  }
}

void FishingAdapter::setFishingDisabled() {
  if (fishing_) {
    fishing_->setDisabled(true);
    core::logDebug("[port:fishing] setFishingDisabled (main/fish.c:45)");
  }
}

void FishingAdapter::setFishingEnabled() {
  if (fishing_) {
    fishing_->setDisabled(false);
    core::logDebug("[port:fishing] setFishingEnabled (main/fish.c:52)");
  }
}

std::vector<FishingCatch> FishingAdapter::apply(GameSession& session,
                                                const game::fishing::FishingOutput& out) {
  std::vector<FishingCatch> catches;
  for (const FishingEvent& event : out.events) {
    switch (event.kind) {
    case FishingEventKind::BaitEaten:
      tackle_.eatBait(event.value);
      break;
    case FishingEventKind::FishCaught: {
      std::optional<FishingCatch> caught = tackle_.land(event);
      if (!caught) {
        break;
      }
      // FISH_tickRod (fish.c:4293): the kind's record, then the partner's count.
      if (event.fishKind >= 0 && std::cmp_less(event.fishKind, records_.size())) {
        auto& record = records_[static_cast<std::size_t>(event.fishKind)];
        caught->newRecord = event.size > record;
        record = std::max(record, event.size);
      }
      if (session.playing()) {
        session.partner().growth().countFishCaught();
      }
      core::logDebug("[port:fishing] FISH_tickRod (fish.c:4297): fish {} of {} cm, kept {}",
                     event.value, event.size, caught->kept);
      catches.push_back(*caught);
      break;
    }
    case FishingEventKind::JunkCaught:
      if (std::optional<FishingCatch> caught = tackle_.land(event)) {
        core::logDebug("[port:fishing] FISH_tickRod (fish.c:4379): item {} stuck, kept {}",
                       event.value, caught->kept);
        catches.push_back(*caught);
      }
      break;
    case FishingEventKind::SeaSerpentLanded:
      // tamerTickFishing: fishing stops on the map and the scene runs (the screen's part).
      if (fishing_) {
        fishing_->setDisabled(true);
      }
      core::logDebug("[port:fishing] tamerTickFishing (main/fish.c:90): the sea serpent landed");
      break;
    default:
      break;
    }
  }
  return catches;
}

std::int32_t FishingAdapter::record(std::int32_t fishKind) const {
  if (fishKind < 0 || std::cmp_greater_equal(fishKind, records_.size())) {
    return 0;
  }
  return records_[static_cast<std::size_t>(fishKind)];
}

} // namespace dwe::session
