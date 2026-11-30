#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/evolution/evolution.hpp>
#include <dwe/game/inventory/cards.hpp>
#include <dwe/game/partner/care_rules.hpp>
#include <dwe/game/save/sections.hpp>
#include <dwe/session/cards_adapter.hpp>
#include <dwe/session/evolution_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/item_keeper.hpp>
#include <dwe/session/poop_adapter.hpp>
#include <dwe/session/poop_care_adapter.hpp>
#include <dwe/session/story_adapter.hpp>

#include <algorithm>
#include <set>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using game::carer::CarerRecord;
using game::carer::Given;
using game::carer::OwnPile;
using game::partner::EventKind;
using game::partner::Tile;

constexpr std::string_view SaveText = "the poop_care save section";
constexpr std::string_view PileText = "a pile";
constexpr std::string_view LegacyText = "a legacy award";
constexpr std::string_view PartnerText = "the partner's awards";
constexpr std::string_view PraiseText = "the day's praises";
constexpr std::string_view ScoreKey = "score";
constexpr std::string_view BagKey = "bag";
constexpr std::string_view ScoopedKey = "scooped";
constexpr std::string_view KitGivenKey = "kit_given";
constexpr std::string_view LevelClaimedKey = "level_claimed";
constexpr std::string_view AchievementsKey = "achievements";
constexpr std::string_view BinsUsedKey = "bins_used";
constexpr std::string_view CityThrowsKey = "city_throws";
constexpr std::string_view PilesKey = "piles";
constexpr std::string_view MapKey = "map";
constexpr std::string_view XKey = "x";
constexpr std::string_view YKey = "y";
constexpr std::string_view DroppedKey = "dropped";
constexpr std::string_view CleanStreakKey = "clean_streak";
constexpr std::string_view WholeDayKey = "whole_day";
constexpr std::string_view LifeKey = "life";
constexpr std::string_view PartnerKey = "partner";
constexpr std::string_view CleanDaysKey = "clean_days";
constexpr std::string_view LegacyKey = "legacy";
constexpr std::string_view SpeciesKey = "species";
constexpr std::string_view AchievementKey = "achievement";
constexpr std::string_view PraiseKey = "praise";
constexpr std::string_view DayKey = "day";
constexpr std::string_view SpokenKey = "spoken";
constexpr std::string_view GiftedKey = "gifted";
constexpr std::string_view GiftsKey = "gifts";
constexpr std::string_view RandomKey = "random";

constexpr std::string_view KitGiven = "poop care: Jijimon hands over the bag and scoop ({}, {})";
constexpr std::string_view NoItem = "poop care: item '{}' is not in data/items; not given";
constexpr std::string_view Scooped = "poop care: scooped {} ({}, {}): {:+} points, bag {}/{}";
constexpr std::string_view Thrown = "poop care: emptied {} piles into bin {}: {:+} points";
constexpr std::string_view DayEnded = "poop care: day ended with {} piles left: {:+} points";
constexpr std::string_view Missing = "poop care: the save has no poop_care section; it starts at 0";

YamlNode number(std::int64_t value) {
  return YamlNode::scalar(std::to_string(value));
}
YamlNode flag(bool value) {
  return YamlNode::scalar(value ? "true" : "false");
}

YamlNode texts(const std::set<std::string>& values) {
  YamlNode list = YamlNode::sequence();
  for (const std::string& value : values) {
    list.append(YamlNode::scalar(value));
  }
  return list;
}

YamlNode numbers(const std::set<std::int32_t>& values) {
  YamlNode list = YamlNode::sequence();
  for (const std::int32_t value : values) {
    list.append(number(value));
  }
  return list;
}

std::set<std::string> readTexts(YamlReader& reader, const YamlNode& root, std::string_view key) {
  std::set<std::string> values;
  for (const YamlNode& entry : reader.sequence(reader.field(root, key), key)) {
    values.insert(reader.text(entry));
  }
  return values;
}

std::set<std::int32_t> readNumbers(YamlReader& reader, const YamlNode& root, std::string_view key) {
  std::set<std::int32_t> values;
  for (const YamlNode& entry : reader.sequence(reader.field(root, key), key)) {
    values.insert(reader.integer<std::int32_t>(entry));
  }
  return values;
}

YamlNode writeRecord(const CarerRecord& record) {
  YamlNode root = YamlNode::mapping();
  root.set(std::string{ScoreKey}, number(record.score));
  root.set(std::string{BagKey}, number(record.bag));
  root.set(std::string{ScoopedKey}, number(record.scooped));
  root.set(std::string{KitGivenKey}, flag(record.kitGiven));
  root.set(std::string{LevelClaimedKey}, number(record.levelClaimed));
  root.set(std::string{AchievementsKey}, texts(record.achievements));
  root.set(std::string{BinsUsedKey}, texts(record.binsUsed));
  root.set(std::string{CityThrowsKey}, number(record.cityThrows));
  YamlNode piles = YamlNode::sequence();
  for (const OwnPile& pile : record.piles) {
    YamlNode entry = YamlNode::mapping();
    entry.set(std::string{MapKey}, YamlNode::scalar(pile.map));
    entry.set(std::string{XKey}, number(pile.x));
    entry.set(std::string{YKey}, number(pile.y));
    entry.set(std::string{DroppedKey}, number(pile.dropped));
    piles.append(std::move(entry));
  }
  root.set(std::string{PilesKey}, std::move(piles));
  root.set(std::string{CleanStreakKey}, number(record.cleanStreak));
  root.set(std::string{WholeDayKey}, flag(record.wholeDay));
  root.set(std::string{LifeKey}, number(record.life));
  YamlNode partner = YamlNode::mapping();
  partner.set(std::string{AchievementsKey}, texts(record.partner.achievements));
  partner.set(std::string{CleanDaysKey}, number(record.partner.cleanDays));
  partner.set(std::string{DroppedKey}, number(record.partner.dropped));
  partner.set(std::string{ScoopedKey}, number(record.partner.scooped));
  root.set(std::string{PartnerKey}, std::move(partner));
  YamlNode legacy = YamlNode::sequence();
  for (const auto& award : record.legacy) {
    YamlNode entry = YamlNode::mapping();
    entry.set(std::string{SpeciesKey}, YamlNode::scalar(award.species));
    entry.set(std::string{LifeKey}, number(award.life));
    entry.set(std::string{AchievementKey}, YamlNode::scalar(award.achievement));
    legacy.append(std::move(entry));
  }
  root.set(std::string{LegacyKey}, std::move(legacy));
  YamlNode praise = YamlNode::mapping();
  praise.set(std::string{DayKey}, number(record.praise.day));
  praise.set(std::string{SpokenKey}, numbers(record.praise.spoken));
  praise.set(std::string{GiftedKey}, numbers(record.praise.gifted));
  praise.set(std::string{GiftsKey}, number(record.praise.gifts));
  root.set(std::string{PraiseKey}, std::move(praise));
  root.set(std::string{RandomKey}, YamlNode::scalar(std::to_string(record.random)));
  return root;
}

core::Result<CarerRecord> readRecord(const YamlNode& root) {
  YamlReader reader;
  if (!reader.expectKeys(root, SaveText,
                         {ScoreKey, BagKey, ScoopedKey, KitGivenKey, LevelClaimedKey,
                          AchievementsKey, BinsUsedKey, PilesKey, CleanStreakKey, WholeDayKey,
                          LifeKey, PartnerKey, LegacyKey, PraiseKey, RandomKey},
                         {CityThrowsKey})) {
    return std::unexpected{reader.error(PoopCareAdapter::SaveName)};
  }
  CarerRecord record;
  record.score = reader.integer<std::int32_t>(reader.field(root, ScoreKey));
  record.bag = reader.integer<std::int32_t>(reader.field(root, BagKey));
  record.scooped = reader.integer<std::int32_t>(reader.field(root, ScoopedKey));
  record.kitGiven = reader.boolean(reader.field(root, KitGivenKey));
  record.levelClaimed = reader.integer<std::int32_t>(reader.field(root, LevelClaimedKey));
  record.achievements = readTexts(reader, root, AchievementsKey);
  record.binsUsed = readTexts(reader, root, BinsUsedKey);
  if (const YamlNode* throws = root.find(CityThrowsKey)) {
    record.cityThrows = reader.integer<std::int32_t>(*throws);
  }
  for (const YamlNode& entry : reader.sequence(reader.field(root, PilesKey), PilesKey)) {
    if (!reader.expectKeys(entry, PileText, {MapKey, XKey, YKey, DroppedKey})) {
      break;
    }
    record.piles.push_back(
        {.map = reader.text(reader.field(entry, MapKey)),
         .x = reader.integer<std::int32_t>(reader.field(entry, XKey)),
         .y = reader.integer<std::int32_t>(reader.field(entry, YKey)),
         .dropped = reader.integer<std::int64_t>(reader.field(entry, DroppedKey))});
  }
  record.cleanStreak = reader.integer<std::int32_t>(reader.field(root, CleanStreakKey));
  record.wholeDay = reader.boolean(reader.field(root, WholeDayKey));
  record.life = reader.integer<std::int32_t>(reader.field(root, LifeKey));
  const YamlNode& partner = reader.field(root, PartnerKey);
  if (reader.expectKeys(partner, PartnerText,
                        {AchievementsKey, CleanDaysKey, DroppedKey, ScoopedKey})) {
    record.partner = {.achievements = readTexts(reader, partner, AchievementsKey),
                      .cleanDays =
                          reader.integer<std::int32_t>(reader.field(partner, CleanDaysKey)),
                      .dropped = reader.integer<std::int32_t>(reader.field(partner, DroppedKey)),
                      .scooped = reader.integer<std::int32_t>(reader.field(partner, ScoopedKey))};
  }
  for (const YamlNode& entry : reader.sequence(reader.field(root, LegacyKey), LegacyKey)) {
    if (!reader.expectKeys(entry, LegacyText, {SpeciesKey, LifeKey, AchievementKey})) {
      break;
    }
    record.legacy.push_back({.species = reader.text(reader.field(entry, SpeciesKey)),
                             .life = reader.integer<std::int32_t>(reader.field(entry, LifeKey)),
                             .achievement = reader.text(reader.field(entry, AchievementKey))});
  }
  const YamlNode& praise = reader.field(root, PraiseKey);
  if (reader.expectKeys(praise, PraiseText, {DayKey, SpokenKey, GiftedKey, GiftsKey})) {
    record.praise = {.day = reader.integer<std::int64_t>(reader.field(praise, DayKey)),
                     .spoken = readNumbers(reader, praise, SpokenKey),
                     .gifted = readNumbers(reader, praise, GiftedKey),
                     .gifts = reader.integer<std::int32_t>(reader.field(praise, GiftsKey))};
  }
  record.random = reader.integer<std::uint64_t>(reader.field(root, RandomKey));
  return reader.finish(std::move(record), PoopCareAdapter::SaveName);
}

} // namespace

class PoopCareAdapter::Serializer final : public game::save::SectionSerializer {
public:
  explicit Serializer(PoopCareAdapter& adapter) : adapter_(&adapter) {}

  [[nodiscard]] core::Result<YamlNode> write() const override {
    return writeRecord(adapter_->record_);
  }

  core::Result<void> read(const YamlNode& state) override {
    auto record = readRecord(state);
    if (!record) {
      return std::unexpected{record.error()};
    }
    adapter_->record_ = std::move(*record);
    return {};
  }

  core::Result<void> readMissing() override {
    core::logInfo("{}", Missing);
    adapter_->record_ = game::carer::newRecord(0);
    adapter_->record_.wholeDay = false;
    return {};
  }

private:
  PoopCareAdapter* adapter_;
};

PoopCareAdapter::PoopCareAdapter(PoopCareDesc desc)
    : desc_(desc), serializer_{std::make_unique<Serializer>(*this)} {}

PoopCareAdapter::~PoopCareAdapter() = default;

ruleset::SectionChecks PoopCareAdapter::sectionChecks() const {
  return {{std::string{game::carer::CarerSectionName},
           [](const ruleset::Section& section) -> core::Result<void> {
             auto rules = game::carer::parseCarerRules(section);
             if (!rules) {
               return std::unexpected{rules.error()};
             }
             return {};
           }}};
}

core::Result<void> PoopCareAdapter::readRules(const ruleset::Ruleset& rules) {
  rules_.reset();
  if (const ruleset::Section* section = rules.section(game::carer::CarerSectionName)) {
    auto read = game::carer::parseCarerRules(*section);
    if (!read) {
      return std::unexpected{read.error()};
    }
    rules_ = std::move(*read);
  }
  if (const ruleset::Section* care = rules.section(game::partner::CareSection)) {
    if (auto careRules = game::partner::readCareRules(*care)) {
      happinessMax_ = careRules->limits.happinessMax;
    }
  }
  return {};
}

core::Result<void> PoopCareAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, *serializer_, game::save::MigrationChain{});
}

core::Result<void> PoopCareAdapter::startNewGame(GameSession& session) {
  record_ = game::carer::newRecord(session.seed());
  notices_.clear();
  return {};
}

void PoopCareAdapter::tick(GameSession& /*session*/, const ruleset::ClockAdvance& /*advance*/) {
  if (!active()) {
    record_.wholeDay = false;
  }
}

void PoopCareAdapter::routePartnerEvent(GameSession& session,
                                        const game::partner::PartnerEvent& event) {
  if (!active()) {
    return;
  }
  switch (event.kind) {
  case EventKind::PoopedOnGround:
    if (!record_.kitGiven) {
      giveKit(session);
    }
    break;
  case EventKind::NewDay:
    for (std::int32_t day = 0; day < std::max(event.value, 1); ++day) {
      endDay(session);
    }
    break;
  case EventKind::Died:
    apply(session, game::carer::endLife(record_, session.partner().state().species));
    break;
  default:
    break;
  }
}

std::int64_t PoopCareAdapter::now(const GameSession& session) const {
  const ruleset::GameTime time = session.clock().time();
  return game::carer::minuteOf(time.year, time.day, time.hour, time.minute,
                               session.clock().rules().daysPerYear);
}

bool PoopCareAdapter::hasKit() const {
  if (!rules_ || desc_.inventory == nullptr) {
    return false;
  }
  const auto kit = desc_.inventory->items().handleOf(rules_->kitItem);
  return kit && desc_.inventory->inventory().totalOf(*kit) > 0;
}

bool PoopCareAdapter::sellsInShop(std::string_view item) const {
  return active() && item == rules_->kitItem && !hasKit();
}

std::int32_t PoopCareAdapter::capacity() const {
  return rules_ ? game::carer::bagCapacity(*rules_, record_) : 0;
}

void PoopCareAdapter::noteDropped(GameSession& session, std::string_view map, Tile tile) {
  if (!active()) {
    return;
  }
  game::carer::noteDropped(
      record_, {.map = std::string{map}, .x = tile.x, .y = tile.y, .dropped = now(session)});
}

bool PoopCareAdapter::scoopable(std::string_view map, Tile tile) const {
  if (!active() || desc_.poop == nullptr) {
    return false;
  }
  const auto piles = desc_.poop->onMap(map);
  return std::ranges::any_of(piles, [&](const auto& pile) { return pile.tile == tile; });
}

ScoopResult PoopCareAdapter::scoop(GameSession& session, std::string_view map, Tile tile,
                                   bool takeFromGround) {
  if (!active()) {
    return ScoopResult::Off;
  }
  if (!hasKit()) {
    return ScoopResult::NoKit;
  }
  if (record_.bag >= capacity()) {
    return ScoopResult::BagFull;
  }
  if (takeFromGround && (desc_.poop == nullptr || !desc_.poop->remove(map, tile))) {
    return ScoopResult::NoPile;
  }
  const bool own = !coop_ || std::ranges::any_of(record_.piles, [&](const OwnPile& pile) {
    return pile.map == map && pile.x == tile.x && pile.y == tile.y;
  });
  const game::carer::Outcome outcome =
      game::carer::scoop(record_, *rules_, map, tile.x, tile.y, now(session), own);
  core::logInfo("{}", core::formatMessage(Scooped, map, tile.x, tile.y, outcome.points, record_.bag,
                                          capacity()));
  apply(session, outcome);
  return ScoopResult::Scooped;
}

ThrowResult PoopCareAdapter::throwAway(GameSession& session, std::string_view bin) {
  if (!active()) {
    return ThrowResult::Off;
  }
  const game::carer::Outcome outcome = game::carer::throwAway(record_, *rules_, bin, cityBins_);
  if (outcome.emptied == 0) {
    return ThrowResult::Empty;
  }
  core::logInfo("{}", core::formatMessage(Thrown, outcome.emptied, bin, outcome.points));
  apply(session, outcome);
  return ThrowResult::Thrown;
}

void PoopCareAdapter::meetResident(GameSession& session, std::int32_t species) {
  if (!active()) {
    return;
  }
  const std::int64_t day = now(session) / (24 * 60);
  const auto praise = game::carer::meetResident(record_, *rules_, species, day);
  if (!praise) {
    return;
  }
  CareNotice notice{.kind = CareNotice::Kind::Praise,
                    .id = rules_->levels[game::carer::levelOf(*rules_, record_.score)].id,
                    .speaker = species,
                    .variant = praise->variant};
  if (praise->gift) {
    game::carer::GiftPool pool = giftPool();
    if (auto gift =
            game::carer::drawGift(record_, *rules_, pool, game::carer::GiftKind::MissingCard)) {
      notice.given.push_back(std::move(*gift));
    }
  }
  notices_.push_back(give(session, std::move(notice)));
}

game::carer::GiftPool PoopCareAdapter::giftPool() const {
  game::carer::GiftPool pool;
  if (desc_.cards != nullptr) {
    if (const game::inventory::CardCollection* cards = desc_.cards->collection()) {
      for (const assets::CardEntry& card : cards->table().cards) {
        if (card.index >= cards->rules().firstListed && card.index <= cards->rules().lastListed &&
            !card.digimon.empty() && cards->copies(card.index) == 0) {
          pool.missingCards.push_back(card.index);
        }
      }
    }
  }
  if (desc_.inventory != nullptr && desc_.evolution != nullptr &&
      desc_.evolution->evolution() != nullptr && desc_.story != nullptr) {
    const auto& tables = desc_.evolution->evolution()->tables();
    for (const assets::ItemEntry& item : desc_.inventory->items().entries()) {
      const auto target = tables.itemTarget(item.id);
      if (target && !desc_.story->raised(*target)) {
        pool.evolutionItems.push_back(item.id);
      }
    }
  }
  return pool;
}

std::string PoopCareAdapter::cardDigimon(std::int32_t card) const {
  if (desc_.cards == nullptr || desc_.cards->collection() == nullptr) {
    return {};
  }
  const auto& cards = desc_.cards->collection()->table().cards;
  const auto found = std::ranges::find(cards, card, &assets::CardEntry::index);
  return found == cards.end() ? std::string{} : found->digimon;
}

void PoopCareAdapter::apply(GameSession& session, const game::carer::Outcome& outcome) {
  if (outcome.points != 0) {
    notices_.push_back({.kind = CareNotice::Kind::Points, .points = outcome.points});
  }
  for (const std::string& id : outcome.achievements) {
    notices_.push_back({.kind = CareNotice::Kind::Achievement, .id = id});
  }
  for (const std::string& id : outcome.partnerAchievements) {
    notices_.push_back({.kind = CareNotice::Kind::PartnerAchievement, .id = id});
  }
  claim(session);
  if (outcome.streak) {
    game::carer::GiftPool pool = giftPool();
    if (auto prize = game::carer::claimStreak(record_, *rules_, outcome, pool)) {
      cheer(session, prize->happiness);
      notices_.push_back(give(session, {.kind = CareNotice::Kind::Streak,
                                        .points = *outcome.streak,
                                        .id = std::to_string(*outcome.streak),
                                        .given = std::move(prize->given)}));
    }
  }
}

void PoopCareAdapter::claim(GameSession& session) {
  game::carer::GiftPool pool = giftPool();
  for (game::carer::LevelPrize& prize : game::carer::claimLevels(record_, *rules_, pool)) {
    cheer(session, prize.happiness);
    notices_.push_back(give(session, {.kind = CareNotice::Kind::Level,
                                      .id = rules_->levels[prize.level].id,
                                      .given = std::move(prize.given)}));
  }
}

CareNotice PoopCareAdapter::give(GameSession& /*session*/, CareNotice notice) {
  for (const Given& given : notice.given) {
    if (given.card && desc_.cards != nullptr) {
      if (!desc_.cards->giveCopy(*given.card)) {
        notice.kept = true;
      }
    }
    if (given.item) {
      giveItem(given.item->item, given.item->count, notice.kept);
    }
  }
  return notice;
}

bool PoopCareAdapter::giveItem(std::string_view item, std::int32_t count, bool& kept) {
  if (desc_.inventory == nullptr) {
    return false;
  }
  const auto handle = desc_.inventory->items().handleOf(item);
  if (!handle) {
    core::logWarning("{}", core::formatMessage(NoItem, item));
    return false;
  }
  const auto added = desc_.inventory->inventory().add(*handle, count);
  const std::int32_t left = added.refused;
  if (left <= 0) {
    return true;
  }
  kept = true;
  return desc_.keeper != nullptr && desc_.keeper->keep(*handle, left);
}

void PoopCareAdapter::cheer(GameSession& session, std::int32_t happiness) {
  if (happiness <= 0) {
    return;
  }
  game::partner::PartnerState state = session.partner().state();
  state.mood.happiness = std::min(state.mood.happiness + happiness, happinessMax_);
  session.partner().takeStoryChange(std::move(state));
}

void PoopCareAdapter::endDay(GameSession& session) {
  if (desc_.poop != nullptr) {
    game::carer::forgetGone(record_, [&](const OwnPile& pile) {
      const auto piles = desc_.poop->onMap(pile.map);
      return std::ranges::any_of(
          piles, [&](const auto& ground) { return ground.tile == Tile{.x = pile.x, .y = pile.y}; });
    });
  }
  const auto left = static_cast<std::int32_t>(record_.piles.size());
  const game::carer::Outcome outcome = game::carer::endDay(record_, *rules_, left);
  core::logInfo("{}", core::formatMessage(DayEnded, left, outcome.points));
  apply(session, outcome);
}

void PoopCareAdapter::giveKit(GameSession& /*session*/) {
  record_.kitGiven = true;
  bool kept = false;
  if (hasKit() || !giveItem(rules_->kitItem, 1, kept)) {
    return;
  }
  core::logInfo("{}", core::formatMessage(KitGiven, rules_->kitItem, kept));
  notices_.push_back({.kind = CareNotice::Kind::Kit, .id = rules_->kitItem, .kept = kept});
}

} // namespace dwe::session
