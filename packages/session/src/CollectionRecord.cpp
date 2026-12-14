#include <CollectionRecord.hpp>
#include <YamlReader.hpp>

#include <string>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using IdSet = std::set<std::string, std::less<>>;

constexpr std::string_view MedalsKey = "medals";
constexpr std::string_view CupsWonKey = "cups_won";
constexpr std::string_view TiersKey = "tiers";
constexpr std::string_view TierMedalKey = "medal";
constexpr std::string_view TierReachedKey = "reached";
using TierMap = std::map<std::string, std::int32_t, std::less<>>;

YamlNode idList(const IdSet& ids) {
  YamlNode list = YamlNode::sequence();
  for (const std::string& id : ids) {
    list.append(YamlNode::scalar(id, YamlNode::ScalarStyle::Quoted));
  }
  return list;
}

IdSet readIds(YamlReader& reader, const YamlNode& state, std::string_view key) {
  IdSet ids;
  for (const YamlNode& id : reader.sequence(reader.field(state, key), key)) {
    ids.insert(reader.text(id));
  }
  return ids;
}

YamlNode tierList(const TierMap& tiers) {
  YamlNode list = YamlNode::sequence();
  for (const auto& [medal, reached] : tiers) {
    YamlNode entry = YamlNode::mapping();
    entry.set(std::string{TierMedalKey}, YamlNode::scalar(medal, YamlNode::ScalarStyle::Quoted));
    entry.set(std::string{TierReachedKey}, YamlNode::scalar(std::to_string(reached)));
    list.append(std::move(entry));
  }
  return list;
}

TierMap readTiers(YamlReader& reader, const YamlNode& state) {
  TierMap tiers;
  const YamlNode* list = state.find(TiersKey);
  if (list == nullptr) {
    return tiers;
  }
  for (const YamlNode& entry : reader.sequence(*list, TiersKey)) {
    if (reader.expectKeys(entry, TiersKey, {TierMedalKey, TierReachedKey})) {
      tiers[reader.text(reader.field(entry, TierMedalKey))] =
          reader.integer<std::int32_t>(reader.field(entry, TierReachedKey));
    }
  }
  return tiers;
}

} // namespace

class CollectionRecord::Serializer final : public game::save::SectionSerializer {
public:
  explicit Serializer(CollectionRecord& record) : record_(&record) {}

  [[nodiscard]] core::Result<YamlNode> write() const override {
    YamlNode root = YamlNode::mapping();
    root.set(std::string{MedalsKey}, idList(record_->held_.medals));
    root.set(std::string{CupsWonKey}, idList(record_->held_.cupsWon));
    root.set(std::string{TiersKey}, tierList(record_->held_.tiers));
    return root;
  }

  core::Result<void> read(const YamlNode& state) override {
    YamlReader reader;
    Held held;
    if (reader.expectKeys(state, SaveName, {MedalsKey, CupsWonKey}, {TiersKey})) {
      held.medals = readIds(reader, state, MedalsKey);
      held.cupsWon = readIds(reader, state, CupsWonKey);
      held.tiers = readTiers(reader, state);
    }
    if (!reader.ok()) {
      return std::unexpected{reader.error(SaveName)};
    }
    record_->held_ = std::move(held);
    return {};
  }

  core::Result<void> readMissing() override {
    record_->held_ = {};
    return {};
  }

private:
  CollectionRecord* record_;
};

CollectionRecord::CollectionRecord() : serializer_(std::make_unique<Serializer>(*this)) {}

CollectionRecord::~CollectionRecord() = default;

core::Result<void> CollectionRecord::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, *serializer_, game::save::MigrationChain{});
}

core::Result<void> CollectionRecord::startNewGame(GameSession& /*session*/) {
  held_ = {};
  return {};
}

void CollectionRecord::giveMedal(std::string_view medal) {
  held_.medals.emplace(medal);
}

bool CollectionRecord::holdsMedal(std::string_view medal) const {
  return held_.medals.contains(medal);
}

std::int32_t CollectionRecord::tierOf(std::string_view medal) const {
  const auto found = held_.tiers.find(medal);
  return found != held_.tiers.end() ? found->second : 0;
}

void CollectionRecord::reachTier(std::string_view medal, std::int32_t tiers) {
  if (tiers > tierOf(medal)) {
    held_.tiers.insert_or_assign(std::string{medal}, tiers);
  }
}

void CollectionRecord::markCupWon(std::string_view cup) {
  held_.cupsWon.emplace(cup);
}

bool CollectionRecord::cupWon(std::string_view cup) const {
  return held_.cupsWon.contains(cup);
}

} // namespace dwe::session
