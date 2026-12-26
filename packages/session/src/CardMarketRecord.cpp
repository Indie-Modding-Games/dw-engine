#include <CardMarketRecord.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::session {

namespace {

namespace market = game::card_market;
using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SetsKey = "sets";
constexpr std::string_view SetKey = "set";
constexpr std::string_view SinceSKey = "since_s";
constexpr std::string_view SinceSsKey = "since_ss";
constexpr std::string_view FeaturedKey = "featured";
constexpr std::string_view FeaturedSureKey = "featured_sure";
constexpr std::string_view OpenedKey = "opened";
constexpr std::string_view LastKey = "last";
constexpr std::string_view ShinyKey = "shiny";
constexpr std::string_view FreePacksKey = "free_packs";
constexpr std::string_view DuelPacksKey = "duel_packs";
constexpr std::string_view PackKey = "pack";
constexpr std::string_view CountKey = "count";
constexpr std::string_view ShelvesKey = "shelves";
constexpr std::string_view CollectorsKey = "collectors";
constexpr std::string_view PointsKey = "points";
constexpr std::string_view StepsKey = "steps";
constexpr std::string_view ShinyChoicesKey = "shiny_choices";
constexpr std::string_view BackKey = "back";

YamlNode numberNode(std::int64_t value) {
  return YamlNode::scalar(std::format("{}", value));
}

void set(YamlNode& row, std::string_view key, YamlNode value) {
  row.set(std::string{key}, std::move(value));
}

YamlNode rarities(const std::vector<market::Rarity>& values) {
  YamlNode list = YamlNode::sequence();
  for (const market::Rarity rarity : values) {
    list.append(YamlNode::scalar(std::string{market::RarityNames.at(market::indexOf(rarity))}));
  }
  return list;
}

template <class Counts>
YamlNode pairs(const Counts& counts) {
  YamlNode list = YamlNode::sequence();
  for (const auto& [key, count] : counts) {
    YamlNode pair = YamlNode::sequence();
    pair.append(numberNode(key));
    pair.append(numberNode(count));
    list.append(std::move(pair));
  }
  return list;
}

YamlNode setRow(const std::string& id, const SetRecord& record) {
  YamlNode row = YamlNode::mapping();
  set(row, SetKey, YamlNode::scalar(id));
  set(row, SinceSKey, numberNode(record.counters.sinceS));
  set(row, SinceSsKey, numberNode(record.counters.sinceSs));
  set(row, FeaturedKey, numberNode(record.counters.featured));
  set(row, FeaturedSureKey, YamlNode::scalar(record.counters.featuredSure ? "true" : "false"));
  set(row, OpenedKey, numberNode(record.counters.opened));
  set(row, LastKey, rarities(record.last));
  return row;
}

std::vector<market::Rarity> readRarities(YamlReader& reader, const YamlNode& row,
                                         std::string_view key) {
  std::vector<market::Rarity> values;
  for (const YamlNode& item : reader.sequence(reader.field(row, key), key)) {
    const std::string name = reader.text(item);
    const auto found = std::ranges::find(market::RarityNames, name);
    if (found == market::RarityNames.end()) {
      reader.fail(item, "not a card rarity");
      return values;
    }
    values.push_back(static_cast<market::Rarity>(found - market::RarityNames.begin()));
  }
  return values;
}

std::int32_t count(YamlReader& reader, const YamlNode& row, std::string_view key) {
  return std::max(0, reader.integer<std::int32_t>(reader.field(row, key)));
}

void readSets(YamlReader& reader, const YamlNode& node, CardMarketState& state) {
  for (const YamlNode& row : reader.sequence(reader.field(node, SetsKey), SetsKey)) {
    if (!reader.expectKeys(
            row, SetsKey,
            {SetKey, SinceSKey, SinceSsKey, FeaturedKey, FeaturedSureKey, OpenedKey, LastKey})) {
      return;
    }
    SetRecord& record = state.sets[reader.text(reader.field(row, SetKey))];
    record.counters = {.sinceS = count(reader, row, SinceSKey),
                       .sinceSs = count(reader, row, SinceSsKey),
                       .featured = count(reader, row, FeaturedKey),
                       .featuredSure = reader.boolean(reader.field(row, FeaturedSureKey)),
                       .opened = count(reader, row, OpenedKey)};
    record.last = readRarities(reader, row, LastKey);
  }
}

// The shops' packs or the collectors' days, by their number. An older save has none: every shelf is
// full and nobody waits.
void readByNumber(YamlReader& reader, const YamlNode& node, std::string_view key,
                  std::map<std::int32_t, std::int32_t>& counts) {
  const YamlNode* rows = node.find(key);
  if (rows == nullptr) {
    return;
  }
  for (const YamlNode& pair : reader.sequence(*rows, key)) {
    if (const auto items = reader.sequence(pair, key, 2); items.size() == 2) {
      counts[reader.integer<std::int32_t>(items[0])] =
          std::max(0, reader.integer<std::int32_t>(items[1]));
    }
  }
}

void readShiny(YamlReader& reader, const YamlNode& node, CardMarketState& state) {
  for (const YamlNode& pair : reader.sequence(reader.field(node, ShinyKey), ShinyKey)) {
    if (const auto items = reader.sequence(pair, ShinyKey, 2); items.size() == 2) {
      state.shiny[reader.integer<market::CardId>(items[0])] =
          reader.integer<std::uint8_t>(items[1]);
    }
  }
}

using PackCounts = std::map<std::string, std::int32_t>;

PackCounts readPacks(YamlReader& reader, const YamlNode& rows, std::string_view key) {
  PackCounts packs;
  for (const YamlNode& row : reader.sequence(rows, key)) {
    if (reader.expectKeys(row, key, {PackKey, CountKey})) {
      packs[reader.text(reader.field(row, PackKey))] = count(reader, row, CountKey);
    }
  }
  return packs;
}

YamlNode packRows(const PackCounts& packs) {
  YamlNode rows = YamlNode::sequence();
  for (const auto& [id, packCount] : packs) {
    YamlNode row = YamlNode::mapping();
    set(row, PackKey, YamlNode::scalar(id));
    set(row, CountKey, numberNode(packCount));
    rows.append(std::move(row));
  }
  return rows;
}

} // namespace

core::Result<YamlNode> CardMarketRecord::write() const {
  YamlNode sets = YamlNode::sequence();
  for (const auto& [id, record] : state_.sets) {
    sets.append(setRow(id, record));
  }
  YamlNode shiny = pairs(state_.shiny);
  YamlNode steps = YamlNode::sequence();
  for (const std::string& step : state_.steps) {
    steps.append(YamlNode::scalar(step));
  }
  YamlNode root = YamlNode::mapping();
  set(root, SetsKey, std::move(sets));
  set(root, ShinyKey, std::move(shiny));
  set(root, FreePacksKey, packRows(state_.freePacks));
  set(root, DuelPacksKey, packRows(state_.duelPacks));
  set(root, ShelvesKey, pairs(state_.shelves));
  if (!state_.collectors.empty()) {
    set(root, CollectorsKey, pairs(state_.collectors));
  }
  set(root, PointsKey, numberNode(state_.points));
  set(root, StepsKey, std::move(steps));
  set(root, ShinyChoicesKey, rarities(state_.shinyChoices));
  set(root, BackKey, YamlNode::scalar(state_.back));
  return root;
}

core::Result<void> CardMarketRecord::read(const YamlNode& node) {
  YamlReader reader;
  CardMarketState state;
  if (reader.expectKeys(
          node, SaveName,
          {SetsKey, ShinyKey, FreePacksKey, PointsKey, StepsKey, ShinyChoicesKey, BackKey},
          {ShelvesKey, DuelPacksKey, CollectorsKey})) {
    readSets(reader, node, state);
    readShiny(reader, node, state);
    state.freePacks = readPacks(reader, reader.field(node, FreePacksKey), FreePacksKey);
    if (const YamlNode* won = node.find(DuelPacksKey); won != nullptr) {
      state.duelPacks = readPacks(reader, *won, DuelPacksKey);
    }
    readByNumber(reader, node, ShelvesKey, state.shelves);
    readByNumber(reader, node, CollectorsKey, state.collectors);
    state.points = count(reader, node, PointsKey);
    for (const YamlNode& step : reader.sequence(reader.field(node, StepsKey), StepsKey)) {
      state.steps.insert(reader.text(step));
    }
    state.shinyChoices = readRarities(reader, node, ShinyChoicesKey);
    state.back = reader.text(reader.field(node, BackKey));
  }
  auto read = reader.finish(std::move(state), std::string{SaveName});
  if (!read) {
    return std::unexpected{read.error()};
  }
  state_ = std::move(*read);
  return {};
}

core::Result<void> CardMarketRecord::readMissing() {
  state_ = {};
  return {};
}

} // namespace dwe::session
