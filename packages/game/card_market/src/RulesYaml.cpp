#include <CardMarketRules.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <Ruleset.hpp>
#include <YamlReader.hpp>

#include <numeric>
#include <set>
#include <utility>

namespace dwe::game::card_market {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view IdKey = "id";
constexpr std::string_view SetsKey = "sets";
constexpr std::string_view SetKey = "set";
constexpr std::string_view CardsKey = "cards";
constexpr std::string_view RollsKey = "rolls";
constexpr std::string_view RollKey = "roll";
constexpr std::string_view SlotsKey = "slots";
constexpr std::string_view CountKey = "count";
constexpr std::string_view CreatureKey = "creature";
constexpr std::string_view OddsKey = "odds";
constexpr std::string_view LastKey = "last";
constexpr std::string_view PityKey = "pity";
constexpr std::string_view SWithinKey = "s_within";
constexpr std::string_view SsRisesFromKey = "ss_rises_from";
constexpr std::string_view SsStepKey = "ss_step";
constexpr std::string_view SsSureAtKey = "ss_sure_at";
constexpr std::string_view FeaturedKey = "featured";
constexpr std::string_view ShinyOneInKey = "shiny_one_in";
constexpr std::string_view PacksKey = "packs";
constexpr std::string_view PackKey = "pack";
constexpr std::string_view OriginalKey = "original";
constexpr std::string_view DuelWinsKey = "duel_wins";
constexpr std::string_view AlwaysNewKey = "always_new";
constexpr std::string_view PriceKey = "price";
constexpr std::string_view BoxKey = "box";
constexpr std::string_view ShopsKey = "shops";
constexpr std::string_view MapKey = "map";
constexpr std::string_view ShelfKey = "shelf";
constexpr std::string_view ShelfSizeKey = "size";
constexpr std::string_view PerDayKey = "per_day";
constexpr std::string_view SparesKey = "spares";
constexpr std::string_view KeepKey = "keep";
constexpr std::string_view BitsKey = "bits";
constexpr std::string_view PointsKey = "points";
constexpr std::string_view ExchangeKey = "exchange";
constexpr std::string_view CollectorsKey = "collectors";
constexpr std::string_view TakesKey = "takes";
constexpr std::string_view CardKey = "card";
constexpr std::string_view DaysKey = "days";
constexpr std::string_view HistoryKey = "history";
constexpr std::string_view AlbumKey = "album";
constexpr std::string_view BackKey = "back";
constexpr std::string_view TableKey = "table";
constexpr std::string_view ShinyKey = "shiny";
// The free packs of an album step: of the set the player has the fewest cards of.
constexpr std::string_view AnotherPack = "another";

std::string textAt(YamlReader& reader, const YamlNode& row, std::string_view key) {
  const YamlNode* node = row.find(key);
  return node != nullptr ? reader.text(*node) : std::string{};
}

bool flagAt(YamlReader& reader, const YamlNode& row, std::string_view key) {
  const YamlNode* node = row.find(key);
  return node != nullptr && reader.boolean(*node);
}

std::int32_t positive(YamlReader& reader, const YamlNode& row, std::string_view key) {
  return assets::positiveInteger(reader, row, key, "{} must be 1 or more");
}

std::int32_t percentAt(YamlReader& reader, const YamlNode& row, std::string_view key) {
  const auto value = reader.integer<std::int32_t>(reader.field(row, key));
  if (reader.ok() && (value < 0 || value > Percent)) {
    reader.fail(reader.field(row, key), "a percent goes from 0 to 100");
  }
  return value;
}

// A number per rarity; the ones left out are 0.
PerRarity readPerRarity(YamlReader& reader, const YamlNode& row, std::string_view what) {
  PerRarity values{};
  if (reader.expectKeys(row, what, {}, {"c", "r", "s", "ss"})) {
    for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
      values.at(rarity) =
          reader.optionalInteger<std::int32_t>(row, RarityNames.at(rarity)).value_or(0);
      if (reader.ok() && values.at(rarity) < 0) {
        reader.fail(row, "a rarity's number cannot be negative");
      }
    }
  }
  return values;
}

template <class Items>
std::size_t referenceTo(YamlReader& reader, const YamlNode& at, const Items& items) {
  const std::string id = reader.text(at);
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (items[i].id == id) {
      return i;
    }
  }
  if (reader.ok()) {
    reader.fail(at, core::formatMessage("there is no '{}'", id));
  }
  return 0;
}

template <class Items>
void refuseRepeatedId(YamlReader& reader, const YamlNode& at, const Items& items) {
  for (std::size_t i = 0; reader.ok() && i + 1 < items.size(); ++i) {
    if (items[i].id == items.back().id) {
      reader.fail(at, core::formatMessage("'{}' is there twice", items.back().id));
    }
  }
}

void readSetCards(YamlReader& reader, const YamlNode& cards, CardSet& set, std::set<CardId>& seen) {
  for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
    set.cards.at(rarity) = assets::integers<CardId>(reader, cards, RarityNames.at(rarity));
    for (const CardId card : set.cards.at(rarity)) {
      if (reader.ok() && !seen.insert(card).second) {
        reader.fail(cards, core::formatMessage("card {} is in two places", card));
      }
    }
  }
}

void readSets(YamlReader& reader, const YamlNode& root, CardMarketRules& rules) {
  std::set<CardId> seen;
  for (const YamlNode& row : reader.sequence(reader.field(root, SetsKey), SetsKey)) {
    if (!reader.expectKeys(row, SetKey, {IdKey, CardsKey}, {ExchangeKey})) {
      return;
    }
    CardSet& set = rules.sets.emplace_back();
    set.id = reader.text(reader.field(row, IdKey));
    set.exchanged = row.find(ExchangeKey) == nullptr || flagAt(reader, row, ExchangeKey);
    refuseRepeatedId(reader, row, rules.sets);
    const YamlNode& cards = reader.field(row, CardsKey);
    if (!reader.expectKeys(cards, CardsKey, {"c", "r", "s", "ss"})) {
      return;
    }
    readSetCards(reader, cards, set, seen);
  }
}

PackSlot readSlot(YamlReader& reader, const YamlNode& row) {
  PackSlot slot;
  if (reader.expectKeys(row, SlotsKey, {CountKey, OddsKey}, {CreatureKey})) {
    slot.count = positive(reader, row, CountKey);
    slot.creature = flagAt(reader, row, CreatureKey);
    slot.odds = readPerRarity(reader, reader.field(row, OddsKey), OddsKey);
    if (reader.ok() && std::accumulate(slot.odds.begin(), slot.odds.end(), 0) != Percent) {
      reader.fail(reader.field(row, OddsKey), "the odds of a slot add up to 100");
    }
  }
  return slot;
}

PackPity readPity(YamlReader& reader, const YamlNode& row) {
  PackPity pity;
  if (reader.expectKeys(row, PityKey,
                        {SWithinKey, SsRisesFromKey, SsStepKey, SsSureAtKey, FeaturedKey})) {
    pity = {.sWithin = positive(reader, row, SWithinKey),
            .ssRisesFrom = positive(reader, row, SsRisesFromKey),
            .ssStep = percentAt(reader, row, SsStepKey),
            .ssSureAt = positive(reader, row, SsSureAtKey),
            .featured = percentAt(reader, row, FeaturedKey)};
  }
  return pity;
}

void readRolls(YamlReader& reader, const YamlNode& root, CardMarketRules& rules) {
  for (const YamlNode& row : reader.sequence(reader.field(root, RollsKey), RollsKey)) {
    if (!reader.expectKeys(row, RollKey, {IdKey, SlotsKey, LastKey, ShinyOneInKey}, {PityKey})) {
      return;
    }
    PackRoll& roll = rules.rolls.emplace_back();
    roll.id = reader.text(reader.field(row, IdKey));
    refuseRepeatedId(reader, row, rules.rolls);
    for (const YamlNode& slot : reader.sequence(reader.field(row, SlotsKey), SlotsKey)) {
      roll.slots.push_back(readSlot(reader, slot));
    }
    const YamlNode& last = reader.field(row, LastKey);
    if (reader.expectKeys(last, LastKey, {"s", "ss"})) {
      roll.lastS = percentAt(reader, last, "s");
      roll.lastSs = percentAt(reader, last, "ss");
      if (reader.ok() && roll.lastS + roll.lastSs > Percent) {
        reader.fail(last, "the odds of the last card go past 100");
      }
    }
    if (const YamlNode* pity = row.find(PityKey)) {
      roll.pity = readPity(reader, *pity);
    }
    roll.shinyOneIn = reader.integer<std::int32_t>(reader.field(row, ShinyOneInKey));
  }
}

std::optional<PackBox> readBox(YamlReader& reader, const YamlNode& row) {
  const YamlNode* box = row.find(BoxKey);
  if (box == nullptr || !reader.expectKeys(*box, BoxKey, {PacksKey, PriceKey})) {
    return std::nullopt;
  }
  return PackBox{.packs = positive(reader, *box, PacksKey),
                 .price = positive(reader, *box, PriceKey)};
}

// Whether the sets of a pack have a card of every rarity it can give.
void checkPools(YamlReader& reader, const YamlNode& at, const CardMarketRules& rules,
                const PackDef& pack) {
  const PackRoll& roll = rules.rolls.at(pack.roll);
  PerRarity odds{0, Percent - roll.lastS - roll.lastSs, roll.lastS, roll.lastSs};
  for (const PackSlot& slot : roll.slots) {
    for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
      odds.at(rarity) += slot.odds.at(rarity);
    }
  }
  for (const std::size_t set : pack.sets) {
    for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
      if (odds.at(rarity) > 0 && rules.sets.at(set).cards.at(rarity).empty()) {
        reader.fail(at, core::formatMessage("the set '{}' has no card of rarity '{}'",
                                            rules.sets.at(set).id, RarityNames.at(rarity)));
      }
    }
  }
}

void readPacks(YamlReader& reader, const YamlNode& root, CardMarketRules& rules) {
  for (const YamlNode& row : reader.sequence(reader.field(root, PacksKey), PacksKey)) {
    if (!reader.expectKeys(
            row, PackKey, {IdKey},
            {OriginalKey, AlwaysNewKey, SetsKey, RollKey, PriceKey, BoxKey, DuelWinsKey})) {
      return;
    }
    PackDef& pack = rules.packs.emplace_back();
    pack.id = reader.text(reader.field(row, IdKey));
    refuseRepeatedId(reader, row, rules.packs);
    pack.original = flagAt(reader, row, OriginalKey);
    pack.alwaysNew = reader.optionalInteger<std::int32_t>(row, AlwaysNewKey).value_or(0);
    pack.price = reader.optionalInteger<std::int32_t>(row, PriceKey).value_or(0);
    pack.box = readBox(reader, row);
    pack.duelWins = row.find(DuelWinsKey) != nullptr ? positive(reader, row, DuelWinsKey) : 0;
    if (pack.original) {
      continue;
    }
    pack.roll = referenceTo(reader, reader.field(row, RollKey), rules.rolls);
    for (const YamlNode& set : reader.sequence(reader.field(row, SetsKey), SetsKey)) {
      pack.sets.push_back(referenceTo(reader, set, rules.sets));
    }
    if (!reader.ok()) {
      return;
    }
    if (pack.sets.empty()) {
      reader.fail(row, "a pack draws from one set or more");
      return;
    }
    checkPools(reader, row, rules, pack);
  }
}

void readShelf(YamlReader& reader, const YamlNode& root, CardMarketRules& rules) {
  const YamlNode* row = root.find(ShelfKey);
  if (row == nullptr || !reader.expectKeys(*row, ShelfKey, {ShelfSizeKey, PerDayKey})) {
    return;
  }
  rules.shelf = PackShelf{.size = positive(reader, *row, ShelfSizeKey),
                          .perDay = positive(reader, *row, PerDayKey)};
  for (const PackDef& pack : rules.packs) {
    if (reader.ok() && pack.box && pack.box->packs > rules.shelf->size) {
      reader.fail(*row, core::formatMessage("a box of '{}' does not fit on the shelf", pack.id));
    }
  }
}

void readShops(YamlReader& reader, const YamlNode& root, CardMarketRules& rules) {
  for (const YamlNode& row : reader.sequence(reader.field(root, ShopsKey), ShopsKey)) {
    if (!reader.expectKeys(row, ShopsKey, {IdKey, PacksKey}, {MapKey, ExchangeKey})) {
      return;
    }
    ShopDef& shop = rules.shops.emplace_back();
    shop.id = reader.integer<std::int32_t>(reader.field(row, IdKey));
    shop.map = textAt(reader, row, MapKey);
    shop.exchange = flagAt(reader, row, ExchangeKey);
    refuseRepeatedId(reader, row, rules.shops);
    for (const YamlNode& item : reader.sequence(reader.field(row, PacksKey), PacksKey)) {
      if (!reader.expectKeys(item, PackKey, {PackKey}, {PriceKey, BoxKey})) {
        return;
      }
      const std::size_t number = referenceTo(reader, reader.field(item, PackKey), rules.packs);
      if (!reader.ok()) {
        return;
      }
      const PackDef& pack = rules.packs.at(number);
      const auto box = readBox(reader, item);
      shop.packs.push_back(
          {.pack = number,
           .price = reader.optionalInteger<std::int32_t>(item, PriceKey).value_or(pack.price),
           .box = box ? box : pack.box});
    }
  }
}

void checkCollectorCard(YamlReader& reader, const YamlNode& at, CardId card,
                        const CardMarketRules& rules) {
  if (reader.ok() && !rules.setOf(card)) {
    reader.fail(at, core::formatMessage("card {} is in no set", card));
  }
}

CollectorDef readCollector(YamlReader& reader, const YamlNode& row, const CardMarketRules& rules) {
  CollectorDef collector{.id = reader.integer<std::int32_t>(reader.field(row, IdKey)),
                         .takes = assets::integers<CardId>(reader, row, TakesKey),
                         .bits = row.find(BitsKey) != nullptr ? positive(reader, row, BitsKey) : 0,
                         .card = reader.optionalInteger<CardId>(row, CardKey),
                         .days = row.find(DaysKey) != nullptr ? positive(reader, row, DaysKey) : 0};
  if (reader.ok() && collector.takes.empty()) {
    reader.fail(row, "a collector takes one card or more");
  }
  if (reader.ok() && collector.bits > 0 && collector.card) {
    reader.fail(row, "a collector gives bits or a card, not both");
  }
  std::set<CardId> taken;
  for (const CardId card : collector.takes) {
    checkCollectorCard(reader, row, card, rules);
    if (reader.ok() && !taken.insert(card).second) {
      reader.fail(row, core::formatMessage("card {} is there twice", card));
    }
  }
  if (collector.card) {
    checkCollectorCard(reader, row, *collector.card, rules);
  }
  return collector;
}

void readCollectors(YamlReader& reader, const YamlNode& root, CardMarketRules& rules) {
  const YamlNode* rows = root.find(CollectorsKey);
  if (rows == nullptr) {
    return;
  }
  for (const YamlNode& row : reader.sequence(*rows, CollectorsKey)) {
    if (!reader.expectKeys(row, CollectorsKey, {IdKey, TakesKey}, {BitsKey, CardKey, DaysKey})) {
      return;
    }
    rules.collectors.push_back(readCollector(reader, row, rules));
    refuseRepeatedId(reader, row, rules.collectors);
  }
}

AlbumPrize readPrize(YamlReader& reader, const YamlNode& row, const CardMarketRules& rules) {
  AlbumPrize prize{.back = textAt(reader, row, BackKey),
                   .table = textAt(reader, row, TableKey),
                   .pack = std::nullopt,
                   .packOfAnother = false,
                   .packs = 0,
                   .shiny = std::nullopt};
  if (const YamlNode* packs = row.find(PacksKey);
      packs != nullptr && reader.expectKeys(*packs, PacksKey, {PackKey, CountKey})) {
    prize.packs = positive(reader, *packs, CountKey);
    const YamlNode& pack = reader.field(*packs, PackKey);
    prize.packOfAnother = reader.text(pack) == AnotherPack;
    if (!prize.packOfAnother) {
      prize.pack = referenceTo(reader, pack, rules.packs);
    }
  }
  if (const YamlNode* shiny = row.find(ShinyKey)) {
    const std::string name = reader.text(*shiny);
    for (std::size_t rarity = 0; rarity < Rarities; ++rarity) {
      if (RarityNames.at(rarity) == name) {
        prize.shiny = static_cast<Rarity>(rarity);
      }
    }
    if (reader.ok() && !prize.shiny) {
      reader.fail(*shiny, core::formatMessage("there is no rarity '{}'", name));
    }
  }
  return prize;
}

void readAlbum(YamlReader& reader, const YamlNode& root, CardMarketRules& rules) {
  for (const YamlNode& row : reader.sequence(reader.field(root, AlbumKey), AlbumKey)) {
    if (!reader.expectKeys(row, AlbumKey, {IdKey},
                           {SetKey, CardsKey, BackKey, TableKey, PacksKey, ShinyKey})) {
      return;
    }
    AlbumStep step;
    step.id = reader.text(reader.field(row, IdKey));
    if (const YamlNode* set = row.find(SetKey)) {
      step.set = referenceTo(reader, *set, rules.sets);
    } else {
      step.cards = positive(reader, row, CardsKey);
      if (reader.ok() && std::cmp_greater(step.cards, rules.cardCount())) {
        reader.fail(row, "a step asks for more cards than there are");
      }
    }
    step.prize = readPrize(reader, row, rules);
    rules.album.push_back(std::move(step));
    refuseRepeatedId(reader, row, rules.album);
  }
}

} // namespace

core::Result<CardMarketRules> parseCardMarketRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  CardMarketRules rules;
  if (reader.expectKeys(
          root, CardMarketSectionName,
          {SetsKey, RollsKey, PacksKey, ShopsKey, SparesKey, ExchangeKey, HistoryKey, AlbumKey},
          {ShelfKey, CollectorsKey})) {
    readSets(reader, root, rules);
    readRolls(reader, root, rules);
  }
  if (reader.ok()) {
    readPacks(reader, root, rules);
  }
  if (reader.ok()) {
    readShelf(reader, root, rules);
    readShops(reader, root, rules);
    readAlbum(reader, root, rules);
    readCollectors(reader, root, rules);
    const YamlNode& spares = reader.field(root, SparesKey);
    if (reader.expectKeys(spares, SparesKey, {KeepKey, BitsKey, PointsKey})) {
      rules.spares = {.keep = positive(reader, spares, KeepKey),
                      .bits = readPerRarity(reader, reader.field(spares, BitsKey), BitsKey),
                      .points = readPerRarity(reader, reader.field(spares, PointsKey), PointsKey)};
    }
    rules.exchange = readPerRarity(reader, reader.field(root, ExchangeKey), ExchangeKey);
    rules.history = positive(reader, root, HistoryKey);
  }
  return reader.finish(std::move(rules), section.file);
}

} // namespace dwe::game::card_market
