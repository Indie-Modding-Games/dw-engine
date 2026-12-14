#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <DailyPickups.hpp>
#include <GameSession.hpp>
#include <SaveSections.hpp>
#include <SectionRules.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SectionText = "the daily ground pickups";
constexpr std::string_view OncePerDayKey = "once_per_day";
constexpr std::string_view MapsKey = "maps";
constexpr std::string_view CellKey = "cell";
constexpr std::string_view ItemKey = "item";
constexpr std::string_view TakenKey = "taken";
constexpr std::string_view NotMapping = "{}: a mapping of map ids";
constexpr std::size_t CellValues = 2;
// A day of the game: its year and its day of the year, in one ordered number.
constexpr std::int64_t DaysPerYearStamp = 1000;

std::string spotKey(std::string_view map, assets::CollisionCell cell) {
  return std::format("{}@{},{}", map, cell.column, cell.row);
}

std::int64_t dayOf(const GameSession& session) {
  const ruleset::GameTime time = session.clock().time();
  return (static_cast<std::int64_t>(time.year) * DaysPerYearStamp) + time.day;
}

std::vector<DailySpot> readSpots(YamlReader& reader, const YamlNode& node) {
  std::vector<DailySpot> spots;
  for (const YamlNode& spot : reader.sequence(node, MapsKey)) {
    if (!reader.expectKeys(spot, MapsKey, {CellKey, ItemKey})) {
      break;
    }
    const auto cell = reader.sequence(reader.field(spot, CellKey), CellKey, CellValues);
    if (cell.size() == CellValues) {
      spots.push_back({.cell = {.column = reader.integer<std::int32_t>(cell[0]),
                                .row = reader.integer<std::int32_t>(cell[1])},
                       .item = reader.text(reader.field(spot, ItemKey))});
    }
  }
  return spots;
}

} // namespace

core::Result<DailyPickupRules> readDailyPickupRules(const ruleset::Section& section) {
  YamlReader reader;
  DailyPickupRules rules;
  if (!reader.expectKeys(section.node, SectionText, {OncePerDayKey}, {MapsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  rules.oncePerDay = reader.boolean(reader.field(section.node, OncePerDayKey));
  if (const YamlNode* maps = section.node.find(MapsKey)) {
    if (!maps->isMapping()) {
      reader.fail(*maps, core::formatMessage(NotMapping, MapsKey));
    }
    for (const core::YamlEntry& entry :
         maps->isMapping() ? maps->entries() : std::span<const core::YamlEntry>{}) {
      rules.maps.insert_or_assign(entry.key, readSpots(reader, entry.value));
    }
  }
  return reader.finish(std::move(rules), section.file);
}

class DailyPickups::Serializer final : public game::save::SectionSerializer {
public:
  explicit Serializer(DailyPickups& daily) : daily_(&daily) {}

  [[nodiscard]] core::Result<YamlNode> write() const override {
    YamlNode taken = YamlNode::mapping();
    for (const auto& [spot, day] : daily_->taken_) {
      if (day == daily_->day_) {
        taken.set(spot, YamlNode::scalar(std::to_string(day)));
      }
    }
    YamlNode root = YamlNode::mapping();
    root.set(std::string{TakenKey}, std::move(taken));
    return root;
  }

  core::Result<void> read(const YamlNode& state) override {
    YamlReader reader;
    std::map<std::string, std::int64_t, std::less<>> taken;
    if (reader.expectKeys(state, DailyPickupsSave, {TakenKey})) {
      const YamlNode& spots = reader.field(state, TakenKey);
      for (const core::YamlEntry& entry :
           spots.isMapping() ? spots.entries() : std::span<const core::YamlEntry>{}) {
        taken.insert_or_assign(entry.key, reader.integer<std::int64_t>(entry.value));
      }
    }
    auto read = reader.finish(std::move(taken), std::string{DailyPickupsSave});
    if (!read) {
      return std::unexpected{read.error()};
    }
    daily_->taken_ = std::move(*read);
    return {};
  }

  core::Result<void> readMissing() override {
    daily_->taken_.clear();
    return {};
  }

private:
  DailyPickups* daily_;
};

DailyPickups::DailyPickups() : serializer_(std::make_unique<Serializer>(*this)) {}

DailyPickups::~DailyPickups() = default;

ruleset::SectionChecks DailyPickups::sectionChecks() const {
  return {{std::string{DailyPickupsSection}, checkWith(readDailyPickupRules)}};
}

core::Result<void> DailyPickups::readRules(const ruleset::Ruleset& rules) {
  const ruleset::Section* section = rules.section(DailyPickupsSection);
  if (section == nullptr) {
    setRules(std::nullopt);
    return {};
  }
  auto read = readDailyPickupRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  setRules(std::move(*read));
  return {};
}

core::Result<void> DailyPickups::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{DailyPickupsSave}, *serializer_, game::save::MigrationChain{});
}

core::Result<void> DailyPickups::startNewGame(GameSession& session) {
  taken_.clear();
  cells_.clear();
  day_ = dayOf(session);
  return {};
}

void DailyPickups::tick(GameSession& session, const ruleset::ClockAdvance& /*advance*/) {
  day_ = dayOf(session);
}

void DailyPickups::afterLoad(GameSession& session) {
  cells_.clear();
  day_ = dayOf(session);
}

std::span<const DailySpot> DailyPickups::newLoad(std::string_view map) {
  cells_.clear();
  if (!rules_) {
    return {};
  }
  const auto spots = rules_->maps.find(map);
  return spots != rules_->maps.end() ? std::span<const DailySpot>{spots->second}
                                     : std::span<const DailySpot>{};
}

bool DailyPickups::takenToday(std::string_view map, assets::CollisionCell cell, bool always) const {
  const auto spot = taken_.find(spotKey(map, cell));
  return (rules_ || always) && spot != taken_.end() && spot->second == day_;
}

void DailyPickups::laid(assets::CollisionCell cell, bool scripted, bool always) {
  if (always || (rules_ && (!scripted || rules_->oncePerDay))) {
    cells_.push_back(cell);
  }
}

void DailyPickups::taken(std::string_view map, assets::CollisionCell cell) {
  if (std::ranges::find(cells_, cell) != cells_.end()) {
    taken_.insert_or_assign(spotKey(map, cell), day_);
  }
}

} // namespace dwe::session
