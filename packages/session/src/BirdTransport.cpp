#include <BirdTransport.hpp>
#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <Inventory.hpp>
#include <InventoryAdapter.hpp>
#include <SessionYamlFields.hpp>
#include <StoryAdapter.hpp>
#include <StoryState.hpp>
#include <YamlReader.hpp>

#include <format>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view ConfirmKey = "confirm";
constexpr std::string_view ChoicesKey = "choices";
constexpr std::string_view BitsKey = "bits";
constexpr std::string_view BitsSectionKey = "bits_section";
constexpr std::string_view MapVariableKey = "map_variable";
constexpr std::string_view EntryVariableKey = "entry_variable";
constexpr std::string_view TravelSectionKey = "travel_section";
constexpr std::string_view ChoiceLockKey = "choice_lock_trigger";
constexpr std::string_view RefuseSoundKey = "refuse_sound";
constexpr std::string_view DestinationsKey = "destinations";
constexpr std::string_view MapKey = "map";
constexpr std::string_view EntryKey = "entry";
constexpr std::string_view TriggerKey = "trigger";
constexpr std::string_view CostKey = "cost";
constexpr std::string_view SectionKey = "section";

constexpr std::int32_t ByteMost = 0xFF;
constexpr std::int32_t TriggerMost = game::story::BaseTriggerCount - 1;
// A destination on an added map can use the story's extra triggers (StorySectionRules: at most
// 1 << 16); a trigger past the capacity the rules give keeps the place off the list.
constexpr std::int32_t PackTriggerMost = TriggerMost + (1 << 16);
constexpr std::int32_t SectionMost = 0xFFFF;
// calculateBirdramonMenuStrings writes the price in four digits.
constexpr std::int32_t CostMost = 9999;
// birdraFillTargetList keeps a destination's index in seven bits.
constexpr std::size_t DestinationsMost = 0x7F;

void setVariable(game::story::StoryState& story, std::int32_t variable, std::int32_t value) {
  if (auto set = story.setVariable(variable, static_cast<std::uint8_t>(value)); !set) {
    core::logWarning("[port:bird] tickBirdraTransport: {}", set.error().message);
  }
}

BirdDestination readDestination(YamlReader& reader, const YamlNode& place) {
  const YamlNode& map = reader.field(place, MapKey);
  const bool added = map.isScalar() && map.text().find(':') != std::string::npos;
  BirdDestination destination{
      .map = added ? 0 : integerInRange(reader, place, MapKey, ByteMost),
      .entry = integerInRange(reader, place, EntryKey, ByteMost),
      .trigger = integerInRange(reader, place, TriggerKey, added ? PackTriggerMost : TriggerMost),
      .cost = integerInRange(reader, place, CostKey, CostMost),
      .mapId = added ? map.text() : std::string{},
      .section = std::nullopt};
  if (place.find(SectionKey) != nullptr) {
    destination.section = integerInRange(reader, place, SectionKey, SectionMost);
  }
  if (reader.ok() && added && !destination.section) {
    reader.fail(map, "a destination on an added map needs the section that warps there");
  }
  return destination;
}

} // namespace

core::Result<BirdTransportRules> readBirdTransportRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, BirdTransportSection,
                         {LinesSectionKey, BitsSectionKey, LinesKey, MapVariableKey,
                          EntryVariableKey, TravelSectionKey, ChoiceLockKey, RefuseSoundKey,
                          DestinationsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  BirdTransportRules rules{
      .linesSection = integerInRange(reader, root, LinesSectionKey),
      .bitsSection = integerInRange(reader, root, BitsSectionKey),
      .lines = {},
      .mapVariable = integerInRange(reader, root, MapVariableKey, ByteMost),
      .entryVariable = integerInRange(reader, root, EntryVariableKey, ByteMost),
      .travelSection = integerInRange(reader, root, TravelSectionKey, SectionMost),
      .choiceLockTrigger = integerInRange(reader, root, ChoiceLockKey, TriggerMost),
      .refuseSound = {},
      .destinations = {}};
  const YamlNode& lines = reader.field(root, LinesKey);
  if (reader.expectKeys(lines, LinesKey,
                        {GreetingKey, FarewellKey, ConfirmKey, ChoicesKey, BitsKey})) {
    rules.lines = {.greeting = integerInRange(reader, lines, GreetingKey),
                   .farewell = integerInRange(reader, lines, FarewellKey),
                   .confirm = integerInRange(reader, lines, ConfirmKey),
                   .choices = integerInRange(reader, lines, ChoicesKey),
                   .bits = integerInRange(reader, lines, BitsKey)};
  }
  readSound(reader, root, RefuseSoundKey, rules.refuseSound);
  const YamlNode& destinations = reader.field(root, DestinationsKey);
  for (const YamlNode& place : reader.sequence(destinations, DestinationsKey)) {
    if (reader.expectKeys(place, DestinationsKey, {MapKey, EntryKey, TriggerKey, CostKey},
                          {SectionKey})) {
      rules.destinations.push_back(readDestination(reader, place));
    }
  }
  if (reader.ok() && rules.destinations.size() > DestinationsMost) {
    reader.fail(destinations,
                std::format("{} must have at most {} places", DestinationsKey, DestinationsMost));
  }
  return reader.finish(std::move(rules), section.file);
}

std::vector<BirdRow> birdRows(const BirdTransportRules& rules, const game::story::StoryState& story,
                              std::int32_t money, const BirdPlaceOpen& placeOpen) {
  std::vector<BirdRow> rows;
  for (std::size_t at = 0; at < rules.destinations.size(); ++at) {
    const BirdDestination& place = rules.destinations[at];
    if (!story.trigger(place.trigger).value_or(false)) {
      continue;
    }
    // The 0x80 flag: the cost is at most the money.
    rows.push_back({.destination = at,
                    .affordable = place.cost <= money,
                    .open = !place.mapId.empty() || !placeOpen || placeOpen(place.map)});
  }
  return rows;
}

BirdTransport::BirdTransport(BirdTransportDesc desc)
    : SectionSystem{{.section = BirdTransportSection, .read = readBirdTransportRules}},
      desc_(std::move(desc)) {}

core::Result<void> BirdTransport::startNewGame(GameSession& /*session*/) {
  trip_.close();
  return {};
}

const BirdTransportRules& BirdTransport::rules() const {
  DWE_ASSERT(sectionRules().has_value());
  return *sectionRules();
}

std::int32_t BirdTransport::money() const {
  return desc_.inventory != nullptr ? desc_.inventory->inventory().money() : 0;
}

bool BirdTransport::open(const BirdPlaceOpen& placeOpen) {
  if (!sectionRules() || desc_.inventory == nullptr || desc_.story == nullptr) {
    core::logDebug("[port:bird] tickBirdraTransport (shop/script_menu.c:987): no bird_transport "
                   "section, money or story; the routine closes at once");
    return false;
  }
  lines_.load("bird");
  trip_.start(birdRows(*sectionRules(), desc_.story->state(), money(), placeOpen));
  core::logDebug("[port:bird] tickBirdraTransport (shop/script_menu.c:987): state 0, {} places",
                 trip_.rows().size());
  return true;
}

std::string BirdTransport::lineKey(std::int32_t line) const {
  return sectionRules() ? lines_.keyOf(sectionRules()->linesSection, line) : std::string{};
}

std::string BirdTransport::bitsKey() const {
  return sectionRules() ? lines_.keyOf(sectionRules()->bitsSection, sectionRules()->lines.bits)
                        : std::string{};
}

void BirdTrip::start(std::vector<BirdRow> rows) {
  rows_ = std::move(rows);
  picked_.reset();
  open_ = true;
}

void BirdTrip::close() {
  open_ = false;
  rows_.clear();
  picked_.reset();
}

bool BirdTrip::pick(std::size_t row) {
  if (row >= rows_.size() || !rows_[row].pickable()) {
    if (row < rows_.size() && !rows_[row].open) {
      core::logInfo("[port:story-lock] the bird transport keeps map {} closed",
                    (*rules_)->destinations[rows_[row].destination].map);
    }
    return false;
  }
  picked_ = row;
  return true;
}

std::int32_t BirdTrip::travel() {
  DWE_ASSERT(picked_.has_value() && *picked_ < rows_.size());
  const BirdTransportRules& rules = **rules_;
  const BirdDestination& place = rules.destinations[rows_[*picked_].destination];
  game::story::StoryState& story = desc_->story->state();
  if (place.mapId.empty()) {
    setVariable(story, rules.mapVariable, place.map);
  }
  setVariable(story, rules.entryVariable, place.entry);
  // MONEY -= SHOP_VARIABLE: the price the confirm kept.
  desc_->inventory->inventory().spendMoney(place.cost);
  const std::int32_t section = place.section.value_or(rules.travelSection);
  core::logDebug("[port:bird] tickBirdraTransport (shop/script_menu.c:1021): state 5, map {} "
                 "entry {}, {} bits; MAPHEAD section {:#x}",
                 place.mapId.empty() ? std::to_string(place.map) : place.mapId, place.entry,
                 place.cost, section);
  return section;
}

bool BirdTrip::choiceCancellable() const {
  return *rules_ && desc_->story != nullptr &&
         !desc_->story->state().trigger((*rules_)->choiceLockTrigger).value_or(false);
}

} // namespace dwe::session
