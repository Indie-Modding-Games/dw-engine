#include <CoreLog.hpp>
#include <PoopCareSave.hpp>
#include <YamlReader.hpp>

#include <set>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using game::carer::CarerRecord;
using game::carer::OwnPile;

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

YamlNode writePiles(const CarerRecord& record) {
  YamlNode piles = YamlNode::sequence();
  for (const OwnPile& pile : record.piles) {
    YamlNode entry = YamlNode::mapping();
    entry.set(std::string{MapKey}, YamlNode::scalar(pile.map));
    entry.set(std::string{XKey}, number(pile.x));
    entry.set(std::string{YKey}, number(pile.y));
    entry.set(std::string{DroppedKey}, number(pile.dropped));
    piles.append(std::move(entry));
  }
  return piles;
}

YamlNode writePartner(const CarerRecord& record) {
  YamlNode partner = YamlNode::mapping();
  partner.set(std::string{AchievementsKey}, texts(record.partner.achievements));
  partner.set(std::string{CleanDaysKey}, number(record.partner.cleanDays));
  partner.set(std::string{DroppedKey}, number(record.partner.dropped));
  partner.set(std::string{ScoopedKey}, number(record.partner.scooped));
  return partner;
}

YamlNode writeLegacy(const CarerRecord& record) {
  YamlNode legacy = YamlNode::sequence();
  for (const auto& award : record.legacy) {
    YamlNode entry = YamlNode::mapping();
    entry.set(std::string{SpeciesKey}, YamlNode::scalar(award.species));
    entry.set(std::string{LifeKey}, number(award.life));
    entry.set(std::string{AchievementKey}, YamlNode::scalar(award.achievement));
    legacy.append(std::move(entry));
  }
  return legacy;
}

YamlNode writePraise(const CarerRecord& record) {
  YamlNode praise = YamlNode::mapping();
  praise.set(std::string{DayKey}, number(record.praise.day));
  praise.set(std::string{SpokenKey}, numbers(record.praise.spoken));
  praise.set(std::string{GiftedKey}, numbers(record.praise.gifted));
  praise.set(std::string{GiftsKey}, number(record.praise.gifts));
  return praise;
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
  root.set(std::string{PilesKey}, writePiles(record));
  root.set(std::string{CleanStreakKey}, number(record.cleanStreak));
  root.set(std::string{WholeDayKey}, flag(record.wholeDay));
  root.set(std::string{LifeKey}, number(record.life));
  root.set(std::string{PartnerKey}, writePartner(record));
  root.set(std::string{LegacyKey}, writeLegacy(record));
  root.set(std::string{PraiseKey}, writePraise(record));
  root.set(std::string{RandomKey}, YamlNode::scalar(std::to_string(record.random)));
  return root;
}

void readPiles(YamlReader& reader, const YamlNode& root, CarerRecord& record) {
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
}

void readPartner(YamlReader& reader, const YamlNode& root, CarerRecord& record) {
  const YamlNode& partner = reader.field(root, PartnerKey);
  if (reader.expectKeys(partner, PartnerText,
                        {AchievementsKey, CleanDaysKey, DroppedKey, ScoopedKey})) {
    record.partner = {.achievements = readTexts(reader, partner, AchievementsKey),
                      .cleanDays =
                          reader.integer<std::int32_t>(reader.field(partner, CleanDaysKey)),
                      .dropped = reader.integer<std::int32_t>(reader.field(partner, DroppedKey)),
                      .scooped = reader.integer<std::int32_t>(reader.field(partner, ScoopedKey))};
  }
}

void readLegacy(YamlReader& reader, const YamlNode& root, CarerRecord& record) {
  for (const YamlNode& entry : reader.sequence(reader.field(root, LegacyKey), LegacyKey)) {
    if (!reader.expectKeys(entry, LegacyText, {SpeciesKey, LifeKey, AchievementKey})) {
      break;
    }
    record.legacy.push_back({.species = reader.text(reader.field(entry, SpeciesKey)),
                             .life = reader.integer<std::int32_t>(reader.field(entry, LifeKey)),
                             .achievement = reader.text(reader.field(entry, AchievementKey))});
  }
}

void readPraise(YamlReader& reader, const YamlNode& root, CarerRecord& record) {
  const YamlNode& praise = reader.field(root, PraiseKey);
  if (reader.expectKeys(praise, PraiseText, {DayKey, SpokenKey, GiftedKey, GiftsKey})) {
    record.praise = {.day = reader.integer<std::int64_t>(reader.field(praise, DayKey)),
                     .spoken = readNumbers(reader, praise, SpokenKey),
                     .gifted = readNumbers(reader, praise, GiftedKey),
                     .gifts = reader.integer<std::int32_t>(reader.field(praise, GiftsKey))};
  }
}

core::Result<CarerRecord> readRecord(const YamlNode& root) {
  YamlReader reader;
  if (!reader.expectKeys(root, SaveText,
                         {ScoreKey, BagKey, ScoopedKey, KitGivenKey, LevelClaimedKey,
                          AchievementsKey, BinsUsedKey, PilesKey, CleanStreakKey, WholeDayKey,
                          LifeKey, PartnerKey, LegacyKey, PraiseKey, RandomKey},
                         {CityThrowsKey})) {
    return std::unexpected{reader.error(PoopCareSaveName)};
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
  readPiles(reader, root, record);
  record.cleanStreak = reader.integer<std::int32_t>(reader.field(root, CleanStreakKey));
  record.wholeDay = reader.boolean(reader.field(root, WholeDayKey));
  record.life = reader.integer<std::int32_t>(reader.field(root, LifeKey));
  readPartner(reader, root, record);
  readLegacy(reader, root, record);
  readPraise(reader, root, record);
  record.random = reader.integer<std::uint64_t>(reader.field(root, RandomKey));
  return reader.finish(std::move(record), PoopCareSaveName);
}

} // namespace

core::Result<YamlNode> PoopCareSave::write() const {
  return writeRecord(record_);
}

core::Result<void> PoopCareSave::read(const YamlNode& state) {
  auto record = readRecord(state);
  if (!record) {
    return std::unexpected{record.error()};
  }
  record_ = std::move(*record);
  return {};
}

core::Result<void> PoopCareSave::readMissing() {
  core::logInfo("{}", Missing);
  record_ = game::carer::newRecord(0);
  record_.wholeDay = false;
  return {};
}

} // namespace dwe::session
