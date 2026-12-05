#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <FieldItemsAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <StoryAdapter.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <utility>

#include "field_items_messages.hpp"

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view GroundSlotsKey = "ground_slots";
constexpr std::string_view ChestSlotsKey = "chest_slots";
constexpr std::string_view ReachCellsKey = "reach_cells";
constexpr std::string_view PickupSoundKey = "pickup_sound";
constexpr std::string_view PickupPlayerClipKey = "pickup_player_clip";
constexpr std::string_view ToiletSoundKey = "toilet_sound";
constexpr std::string_view SleepSoundKey = "sleep_sound";
constexpr std::string_view PraiseSoundKey = "praise_sound";
constexpr std::string_view ScoldSoundKey = "scold_sound";
constexpr std::string_view FeedKey = "feed";
constexpr std::string_view FeedSoundKey = "sound";
constexpr std::string_view RangeBaseKey = "range_base";
constexpr std::string_view RangePerDistanceKey = "range_per_distance";
constexpr std::string_view TakeDistanceKey = "take_distance";
constexpr std::string_view DefaultKey = "default";
constexpr std::string_view SpeciesKey = "species";
constexpr std::string_view OfferFrameKey = "offer_frame";
constexpr std::string_view HandDownFrameKey = "hand_down_frame";
constexpr std::string_view ClipsKey = "clips";
constexpr std::string_view PlayerOfferKey = "player_offer";
constexpr std::string_view PlayerRefusedKey = "player_refused";
constexpr std::string_view PartnerIdleKey = "partner_idle";
constexpr std::string_view PartnerEatKey = "partner_eat";
constexpr std::string_view PartnerRefuseKey = "partner_refuse";
constexpr std::string_view PartnerCheerKey = "partner_cheer";
constexpr std::string_view ToiletWalkKey = "toilet_walk";
constexpr std::string_view CameraFramesKey = "camera_frames";
constexpr std::string_view PartnerClipKey = "partner_clip";
constexpr std::string_view PraiseScoldKey = "praise_scold";
constexpr std::string_view PraiseKey = "praise";
constexpr std::string_view ScoldKey = "scold";
constexpr std::string_view PlayerClipKey = "player_clip";
constexpr std::string_view TallPlayerClipKey = "tall_player_clip";
constexpr std::string_view BoostedPartnerClipKey = "boosted_partner_clip";
constexpr std::string_view TallFromLevelKey = "tall_from_level";
constexpr std::string_view ShortSpeciesKey = "short_species";
constexpr std::string_view SlotKey = "slot";
constexpr std::string_view SoundKey = "sound";
constexpr std::string_view ChancePercentKey = "chance_percent";
constexpr std::string_view PoolKey = "pool";
constexpr std::string_view MapsKey = "maps";
constexpr std::string_view SpotsKey = "spots";
constexpr std::string_view UnlessTriggerKey = "unless_trigger";
constexpr std::int32_t PercentScale = 100;
// A spot: [column, row], the cell spawn_item takes.
constexpr std::size_t SpotValues = 2;

std::int32_t positive(YamlReader& reader, const YamlNode& root, std::string_view key) {
  const YamlNode& node = reader.field(root, key);
  const auto value = reader.integer<std::int32_t>(node);
  if (reader.ok() && value <= 0) {
    reader.fail(node, core::formatMessage(field_items_messages::NotPositive, key));
  }
  return value;
}

SoundCue soundCue(YamlReader& reader, const YamlNode& root, std::string_view key) {
  const YamlNode& node = reader.field(root, key);
  if (!reader.expectKeys(node, key, {SlotKey, SoundKey})) {
    return {};
  }
  return {.slot = reader.integer<std::int64_t>(reader.field(node, SlotKey)),
          .sound = reader.integer<std::int64_t>(reader.field(node, SoundKey))};
}

FeedClips feedClips(YamlReader& reader, const YamlNode& root) {
  const YamlNode& node = reader.field(root, ClipsKey);
  if (!reader.expectKeys(node, ClipsKey,
                         {PlayerOfferKey, PlayerRefusedKey, PartnerIdleKey, PartnerEatKey,
                          PartnerRefuseKey, PartnerCheerKey})) {
    return {};
  }
  const auto clip = [&](std::string_view key) {
    return reader.integer<std::uint32_t>(reader.field(node, key));
  };
  return {.playerOffer = clip(PlayerOfferKey),
          .playerRefused = clip(PlayerRefusedKey),
          .partnerIdle = clip(PartnerIdleKey),
          .partnerEat = clip(PartnerEatKey),
          .partnerRefuse = clip(PartnerRefuseKey),
          .partnerCheer = clip(PartnerCheerKey)};
}

std::optional<FeedRules> feedRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = root.find(FeedKey);
  if (node == nullptr) {
    return std::nullopt;
  }
  if (!reader.expectKeys(*node, FeedKey,
                         {FeedSoundKey, RangeBaseKey, RangePerDistanceKey, TakeDistanceKey,
                          OfferFrameKey, HandDownFrameKey, ClipsKey})) {
    return std::nullopt;
  }
  const YamlNode& take = reader.field(*node, TakeDistanceKey);
  if (!reader.expectKeys(take, TakeDistanceKey, {DefaultKey, SpeciesKey})) {
    return std::nullopt;
  }
  FeedRules rules{.sound = soundCue(reader, *node, FeedSoundKey),
                  .rangeBase = positive(reader, *node, RangeBaseKey),
                  .rangePerDistance = positive(reader, *node, RangePerDistanceKey),
                  .defaultDistance = positive(reader, take, DefaultKey),
                  .distances = {},
                  .offerFrame = positive(reader, *node, OfferFrameKey),
                  .handDownFrame = positive(reader, *node, HandDownFrameKey),
                  .clips = feedClips(reader, *node)};
  const YamlNode& species = reader.field(take, SpeciesKey);
  if (reader.ok() && !species.isMapping()) {
    reader.fail(species, core::formatMessage(field_items_messages::NotMapping, SpeciesKey));
    return rules;
  }
  for (const core::YamlEntry& entry : species.entries()) {
    rules.distances.emplace(entry.key, positive(reader, species, entry.key));
  }
  return rules;
}

std::optional<std::uint32_t> pickupPlayerClip(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = root.find(PickupPlayerClipKey);
  if (node == nullptr) {
    return std::nullopt;
  }
  return reader.integer<std::uint32_t>(*node);
}

std::optional<ToiletWalkRules> toiletWalkRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = root.find(ToiletWalkKey);
  if (node == nullptr ||
      !reader.expectKeys(*node, ToiletWalkKey, {CameraFramesKey, PartnerClipKey})) {
    return std::nullopt;
  }
  return ToiletWalkRules{.cameraFrames = positive(reader, *node, CameraFramesKey),
                         .partnerClip =
                             reader.integer<std::uint32_t>(reader.field(*node, PartnerClipKey))};
}

std::optional<PraiseScoldRules> praiseScoldRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = root.find(PraiseScoldKey);
  if (node == nullptr ||
      !reader.expectKeys(*node, PraiseScoldKey,
                         {PraiseKey, ScoldKey, TallFromLevelKey, ShortSpeciesKey})) {
    return std::nullopt;
  }
  const YamlNode& praise = reader.field(*node, PraiseKey);
  const YamlNode& scold = reader.field(*node, ScoldKey);
  if (!reader.expectKeys(praise, PraiseKey, {PlayerClipKey, TallPlayerClipKey, PartnerClipKey}) ||
      !reader.expectKeys(scold, ScoldKey, {PlayerClipKey, PartnerClipKey, BoostedPartnerClipKey})) {
    return std::nullopt;
  }
  const auto clip = [&](const YamlNode& parent, std::string_view key) {
    return reader.integer<std::uint32_t>(reader.field(parent, key));
  };
  PraiseScoldRules rules{.praisePlayerClip = clip(praise, PlayerClipKey),
                         .praiseTallPlayerClip = clip(praise, TallPlayerClipKey),
                         .praisePartnerClip = clip(praise, PartnerClipKey),
                         .scoldPlayerClip = clip(scold, PlayerClipKey),
                         .scoldPartnerClip = clip(scold, PartnerClipKey),
                         .boostedScoldPartnerClip = clip(scold, BoostedPartnerClipKey),
                         .tallFromLevel = positive(reader, *node, TallFromLevelKey),
                         .shortSpecies = {}};
  for (const YamlNode& species :
       reader.sequence(reader.field(*node, ShortSpeciesKey), ShortSpeciesKey)) {
    rules.shortSpecies.push_back(reader.text(species));
  }
  return rules;
}

} // namespace

std::uint32_t PraiseScoldRules::praisePlayerClipFor(std::int32_t level,
                                                    std::string_view species) const {
  // tamer.c: tamerTickPraiseScold: the player reaches up to a partner of champion level or higher,
  // save the short ones.
  const bool tall = level >= tallFromLevel && !std::ranges::contains(shortSpecies, species);
  return tall ? praiseTallPlayerClip : praisePlayerClip;
}

float FeedRules::rangeOf(std::string_view species) const {
  const auto found = distances.find(species);
  const std::int32_t distance = found == distances.end() ? defaultDistance : found->second;
  return static_cast<float>(rangeBase + (rangePerDistance * distance));
}

core::Result<FieldItemsRules> readFieldItemRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, field_items_messages::SectionText,
                         {GroundSlotsKey, ChestSlotsKey, ReachCellsKey, PickupSoundKey,
                          ToiletSoundKey, SleepSoundKey, PraiseSoundKey, ScoldSoundKey},
                         {PickupPlayerClipKey, FeedKey, ToiletWalkKey, PraiseScoldKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  const FieldItemsRules rules{.items = {.groundSlots = positive(reader, root, GroundSlotsKey),
                                        .chestSlots = positive(reader, root, ChestSlotsKey),
                                        .reachCells = positive(reader, root, ReachCellsKey)},
                              .pickupSound = soundCue(reader, root, PickupSoundKey),
                              .pickupPlayerClip = pickupPlayerClip(reader, root),
                              .toiletSound = soundCue(reader, root, ToiletSoundKey),
                              .sleepSound = soundCue(reader, root, SleepSoundKey),
                              .praiseSound = soundCue(reader, root, PraiseSoundKey),
                              .scoldSound = soundCue(reader, root, ScoldSoundKey),
                              .feed = feedRules(reader, root),
                              .toiletWalk = toiletWalkRules(reader, root),
                              .praiseScold = praiseScoldRules(reader, root)};
  return reader.finish(rules, section.file);
}

core::Result<RareItemRules> readRareItemRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, field_items_messages::RareSectionText,
                         {ChancePercentKey, PoolKey, MapsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  RareItemRules rules;
  const YamlNode& chance = reader.field(root, ChancePercentKey);
  rules.chancePercent = reader.integer<std::int32_t>(chance);
  if (rules.chancePercent < 0 || rules.chancePercent > PercentScale) {
    reader.fail(chance, core::formatMessage(field_items_messages::NotPercent, ChancePercentKey));
  }
  for (const YamlNode& item : reader.sequence(reader.field(root, PoolKey), PoolKey)) {
    rules.pool.push_back(reader.text(item));
  }
  const YamlNode& maps = reader.field(root, MapsKey);
  if (!maps.isMapping()) {
    reader.fail(maps, core::formatMessage(field_items_messages::NotMapping, MapsKey));
  }
  for (const core::YamlEntry& entry :
       maps.isMapping() ? maps.entries() : std::span<const core::YamlEntry>{}) {
    if (!reader.expectKeys(entry.value, entry.key, {SpotsKey}, {UnlessTriggerKey})) {
      break;
    }
    RareItemMap map{.spots = {},
                    .unlessTrigger =
                        reader.optionalInteger<std::int32_t>(entry.value, UnlessTriggerKey)};
    for (const YamlNode& spot : reader.sequence(reader.field(entry.value, SpotsKey), SpotsKey)) {
      const auto cell = reader.sequence(spot, SpotsKey, SpotValues);
      if (cell.size() == SpotValues) {
        map.spots.push_back({.column = reader.integer<std::int32_t>(cell[0]),
                             .row = reader.integer<std::int32_t>(cell[1])});
      }
    }
    rules.maps.insert_or_assign(entry.key, std::move(map));
  }
  return reader.finish(std::move(rules), section.file);
}

std::vector<RareItemDrop> rollRareItems(std::span<const assets::CollisionCell> spots,
                                        std::int32_t chancePercent,
                                        std::vector<assets::ItemHandle> eligible,
                                        ruleset::Random& random) {
  std::vector<RareItemDrop> drops;
  for (const assets::CollisionCell& cell : spots) {
    if (eligible.empty()) {
      break;
    }
    if (!random.chance(chancePercent)) {
      continue;
    }
    const auto picked =
        static_cast<std::size_t>(random.below(static_cast<std::int32_t>(eligible.size())));
    drops.push_back({.item = eligible[picked], .cell = cell});
    eligible.erase(eligible.begin() + static_cast<std::ptrdiff_t>(picked));
  }
  return drops;
}

FieldItemsAdapter::FieldItemsAdapter(InventoryAdapter& inventory, StoryAdapter& story)
    : inventory_{&inventory}, story_{&story} {}

ruleset::SectionChecks FieldItemsAdapter::sectionChecks() const {
  return {
      {std::string{FieldItemsSection},
       [](const ruleset::Section& section) -> core::Result<void> {
         auto rules = readFieldItemRules(section);
         if (!rules) {
           return std::unexpected{rules.error()};
         }
         return {};
       }},
      {std::string{RareItemsSection}, [](const ruleset::Section& section) -> core::Result<void> {
         auto rules = readRareItemRules(section);
         if (!rules) {
           return std::unexpected{rules.error()};
         }
         return {};
       }}};
}

core::Result<void> FieldItemsAdapter::readRules(const ruleset::Ruleset& rules) {
  const ruleset::Section* section = rules.section(FieldItemsSection);
  if (section == nullptr) {
    core::logDebug("[port:field_items] the ruleset has no field_items section: no ground items");
    items_.setRules({});
    rules_.reset();
    return {};
  }
  auto read = readFieldItemRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  items_.setRules(read->items);
  rules_ = *read;
  rareRules_.reset();
  if (const ruleset::Section* rare = rules.section(RareItemsSection)) {
    auto rareRead = readRareItemRules(*rare);
    if (!rareRead) {
      return std::unexpected{rareRead.error()};
    }
    rareRules_ = std::move(*rareRead);
  }
  return {};
}

bool FieldItemsAdapter::rareItemEligible(assets::ItemHandle item) const {
  if (inventory_->inventory().countOf(item) > 0) {
    return false;
  }
  return std::ranges::none_of(items_.ground().slots(),
                              [&](const auto& lying) { return lying && lying->item == item; });
}

void FieldItemsAdapter::loadMap(std::string_view mapId, std::uint32_t load, float height,
                                ruleset::Random& random) {
  if (!items_.loadMap(mapId, load)) {
    return;
  }
  rareCells_.clear();
  if (!rareItemsOn_ || !rareRules_) {
    return;
  }
  const auto map = rareRules_->maps.find(mapId);
  if (map == rareRules_->maps.end()) {
    return;
  }
  if (map->second.unlessTrigger &&
      story_->state().trigger(*map->second.unlessTrigger).value_or(false)) {
    return;
  }
  std::vector<assets::ItemHandle> eligible;
  for (const std::string& id : rareRules_->pool) {
    const std::optional<assets::ItemHandle> item = inventory_->items().handleOf(id);
    if (!item) {
      core::logWarning("{}", core::formatMessage(field_items_messages::UnknownRareItem, id));
    } else if (rareItemEligible(*item)) {
      eligible.push_back(*item);
    }
  }
  for (const RareItemDrop& drop :
       rollRareItems(map->second.spots, rareRules_->chancePercent, std::move(eligible), random)) {
    if (items_.ground().spawn(drop.item, drop.cell, height)) {
      rareCells_.push_back(drop.cell);
      core::logDebug("[port:field_items] rare item {} at ({}, {})",
                     inventory_->items().at(drop.item).id, drop.cell.column, drop.cell.row);
    }
  }
}

std::optional<assets::ItemHandle> FieldItemsAdapter::itemOf(std::int32_t originalItem) const {
  const assets::ItemEntry* entry = inventory_->items().findByOriginalIndex(originalItem);
  if (entry == nullptr) {
    core::logWarning("{}", core::formatMessage(field_items_messages::UnknownItem, originalItem));
    return std::nullopt;
  }
  return inventory_->items().handleOf(*entry);
}

core::Result<void> FieldItemsAdapter::startNewGame(GameSession& session) {
  bindRandomizer(session);
  return {};
}

void FieldItemsAdapter::afterLoad(GameSession& session) {
  bindRandomizer(session);
}

void FieldItemsAdapter::bindRandomizer(const GameSession& session) {
  randomizer_ = &session.randomizer();
  randomItems_.clear();
  if (randomizer_->settings().items) {
    randomItems_ = inventory_->randomItems(*randomizer_);
  }
}

std::optional<assets::ItemHandle> FieldItemsAdapter::placed(std::string_view mapId,
                                                            std::string_view spot,
                                                            assets::ItemHandle original) const {
  if (randomizer_ == nullptr) {
    return original;
  }
  const auto pick =
      randomizer_->fieldItem(mapId, spot, inventory_->items().at(original).id, randomItems_);
  if (!pick) {
    return original;
  }
  core::logDebug("[randomizer] {} on {} {}: {}", inventory_->items().at(original).id, mapId, spot,
                 *pick);
  return inventory_->items().handleOf(*pick).value_or(original);
}

bool FieldItemsAdapter::spawnItem(std::string_view mapId, std::int32_t originalItem,
                                  assets::CollisionCell cell, float height) {
  items_.enterMap(mapId);
  if (std::ranges::contains(rareCells_, cell)) {
    core::logDebug(
        "[port:field_items] a rare item lies on ({}, {}): the script's item {} stays out",
        cell.column, cell.row, originalItem);
    return true;
  }
  const std::optional<assets::ItemHandle> item = itemOf(originalItem);
  return item &&
         items_.ground().spawn(*placed(mapId, std::format("{},{}", cell.column, cell.row), *item),
                               cell, height);
}

bool FieldItemsAdapter::dropItem(std::string_view mapId, std::string_view item, glm::vec3 position,
                                 const assets::MapCollision& collision,
                                 std::optional<assets::CollisionCell> player) {
  items_.enterMap(mapId);
  const std::optional<assets::ItemHandle> handle = inventory_->items().handleOf(item);
  if (!handle) {
    core::logWarning("{}", core::formatMessage(field_items_messages::UnknownDrop, item));
    return false;
  }
  core::logDebug("[port:field_items] spawnDroppedItems (item.c:2403): {} at ({}, {})", item,
                 position.x, position.z);
  return items_.ground().drop(*handle, position, collision, player);
}

bool FieldItemsAdapter::spawnChest(std::string_view mapId, std::int32_t originalItem,
                                   glm::vec3 position, std::int32_t rotation,
                                   std::int32_t trigger) {
  items_.enterMap(mapId);
  const std::optional<assets::ItemHandle> original = itemOf(originalItem);
  if (!original) {
    return false;
  }
  const std::optional<assets::ItemHandle> item =
      placed(mapId, std::format("chest{}", trigger), *original);
  const bool taken = story_->state().trigger(trigger).value_or(false);
  return items_.chests().spawn({.item = *item,
                                .position = position,
                                .rotation = rotation,
                                .trigger = trigger,
                                .taken = taken});
}

TakeOutcome FieldItemsAdapter::pickUp(std::size_t slot) {
  const auto ground = items_.ground().slots();
  if (slot >= ground.size()) {
    return TakeOutcome::Empty;
  }
  const auto& onGround = ground[slot];
  if (!onGround) {
    return TakeOutcome::Empty;
  }
  game::inventory::Inventory& bag = inventory_->inventory();
  const assets::ItemHandle item = onGround->item;
  // tamerTickPickupItem: giveItem(type, 0) only asks whether the bag has room.
  if (!bag.hasRoomFor(item)) {
    core::logDebug("[port:field_items] tamerTickPickupItem (tamer.c:1450): bag full, slot {}",
                   slot);
    return TakeOutcome::BagFull;
  }
  bag.add(item, 1);
  items_.ground().remove(slot);
  core::logDebug("[port:field_items] pickupItem (item.c:2639): '{}' into the bag",
                 inventory_->items().at(item).id);
  return TakeOutcome::Taken;
}

TakeOutcome FieldItemsAdapter::takeChest(std::size_t chest) {
  const auto chests = items_.chests().slots();
  const auto* placed = chest < chests.size() ? &chests[chest] : nullptr;
  if (placed == nullptr || !placed->has_value() || (*placed)->taken) {
    core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1520): chest {} empty", chest);
    return TakeOutcome::Empty;
  }
  const game::field::Chest& found = **placed;
  game::inventory::Inventory& bag = inventory_->inventory();
  const assets::ItemHandle item = found.item;
  if (!bag.hasRoomFor(item)) {
    core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1557): bag full, chest {}",
                   chest);
    return TakeOutcome::BagFull;
  }
  const std::int32_t trigger = found.trigger;
  if (auto set = story_->state().setTrigger(trigger, true); !set) {
    core::logWarning("{}", core::formatMessage(field_items_messages::TriggerFailed, trigger,
                                               set.error().message));
  }
  items_.chests().markTaken(chest);
  bag.add(item, 1);
  core::logDebug("[port:field_items] tamerTickTakeChest (tamer.c:1565): '{}' into the bag, "
                 "trigger {} set",
                 inventory_->items().at(item).id, trigger);
  return TakeOutcome::Taken;
}

TakeOutcome FieldItemsAdapter::receive(assets::ItemHandle item) {
  game::inventory::Inventory& bag = inventory_->inventory();
  if (!bag.hasRoomFor(item)) {
    core::logWarning("coop: no room in the bag for the granted '{}'",
                     inventory_->items().at(item).id);
    return TakeOutcome::BagFull;
  }
  bag.add(item, 1);
  core::logDebug("coop: '{}' granted into the bag", inventory_->items().at(item).id);
  return TakeOutcome::Taken;
}

} // namespace dwe::session
