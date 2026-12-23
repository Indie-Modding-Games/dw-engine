#include <CardDuelAdapter.hpp>
#include <CardDuelLoader.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <InventoryAdapter.hpp>
#include <RulesetRandom.hpp>
#include <StoryAdapter.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

namespace duel = game::card_duel;
using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view CollectionKey = "collection";
constexpr std::string_view DeckKey = "deck";
constexpr std::string_view DuelsKey = "duels";
constexpr std::string_view WinsKey = "wins";
constexpr std::string_view PracticeDoneKey = "practice_done";
constexpr std::string_view TrainingWinsKey = "training_wins";

YamlNode number(std::uint64_t value) {
  return YamlNode::scalar(std::format("{}", value));
}

std::optional<std::size_t> trainingLevel(CardDuelMode mode) {
  switch (mode) {
  case CardDuelMode::TrainingEasy:
    return 0;
  case CardDuelMode::TrainingNormal:
    return 1;
  case CardDuelMode::TrainingHard:
    return 2;
  default:
    return std::nullopt;
  }
}

core::Result<duel::DeckDef> deckOf(const duel::CardDuelData& data, std::uint16_t id) {
  const duel::DeckDef* deck = data.deck(id);
  if (deck == nullptr) {
    return core::fail(core::formatMessage("card duel: the card pack has no deck {}", id));
  }
  return *deck;
}

std::map<duel::CardId, std::uint8_t> readCollection(YamlReader& reader, const YamlNode& state) {
  std::map<duel::CardId, std::uint8_t> collection;
  for (const YamlNode& pair : reader.sequence(reader.field(state, CollectionKey), CollectionKey)) {
    const auto items = reader.sequence(pair, CollectionKey, 2);
    if (items.size() == 2) {
      collection[reader.integer<duel::CardId>(items[0])] =
          std::min(reader.integer<std::uint8_t>(items[1]), CardDuelRecord::MaxCopies);
    }
  }
  return collection;
}

std::optional<CardDuelDeck> readDeck(YamlReader& reader, const YamlNode& state) {
  const auto deck = reader.sequence(reader.field(state, DeckKey), DeckKey);
  if (deck.empty()) {
    return std::nullopt;
  }
  if (deck.size() != duel::DeckSize) {
    reader.fail(reader.field(state, DeckKey), "a deck has 30 cards");
    return std::nullopt;
  }
  CardDuelDeck cards{};
  for (std::size_t i = 0; i < duel::DeckSize; ++i) {
    cards.at(i) = reader.integer<duel::CardId>(deck[i]);
  }
  return cards;
}

CardDuelStats readStats(YamlReader& reader, const YamlNode& state) {
  CardDuelStats stats;
  stats.duels = reader.integer<std::uint32_t>(reader.field(state, DuelsKey));
  stats.wins = reader.integer<std::uint32_t>(reader.field(state, WinsKey));
  stats.practiceDone = reader.boolean(reader.field(state, PracticeDoneKey));
  const auto training =
      reader.sequence(reader.field(state, TrainingWinsKey), TrainingWinsKey, duel::TrainingLevels);
  for (std::size_t i = 0; i < training.size() && i < duel::TrainingLevels; ++i) {
    stats.trainingWins.at(i) = reader.integer<std::uint32_t>(training[i]);
  }
  return stats;
}

} // namespace

core::Result<YamlNode> CardDuelRecord::write() const {
  YamlNode root = YamlNode::mapping();
  YamlNode collection = YamlNode::sequence();
  for (const auto& [card, count] : collection_) {
    YamlNode pair = YamlNode::sequence();
    pair.append(number(card));
    pair.append(number(count));
    collection.append(std::move(pair));
  }
  root.set(std::string{CollectionKey}, std::move(collection));
  YamlNode deck = YamlNode::sequence();
  if (deck_) {
    for (const duel::CardId card : *deck_) {
      deck.append(number(card));
    }
  }
  root.set(std::string{DeckKey}, std::move(deck));
  root.set(std::string{DuelsKey}, number(stats_.duels));
  root.set(std::string{WinsKey}, number(stats_.wins));
  root.set(std::string{PracticeDoneKey}, YamlNode::scalar(stats_.practiceDone ? "true" : "false"));
  YamlNode training = YamlNode::sequence();
  for (const std::uint32_t won : stats_.trainingWins) {
    training.append(number(won));
  }
  root.set(std::string{TrainingWinsKey}, std::move(training));
  return root;
}

core::Result<void> CardDuelRecord::read(const YamlNode& state) {
  YamlReader reader;
  std::map<duel::CardId, std::uint8_t> collection;
  std::optional<CardDuelDeck> deck;
  CardDuelStats stats;
  const std::string_view saveName = CardDuelAdapter::SaveName;
  if (reader.expectKeys(
          state, saveName,
          {CollectionKey, DeckKey, DuelsKey, WinsKey, PracticeDoneKey, TrainingWinsKey})) {
    collection = readCollection(reader, state);
    deck = readDeck(reader, state);
    stats = readStats(reader, state);
  }
  if (auto done = reader.finish(true, std::string{saveName}); !done) {
    return std::unexpected{done.error()};
  }
  collection_ = std::move(collection);
  deck_ = deck;
  stats_ = stats;
  return {};
}

core::Result<void> CardDuelRecord::readMissing() {
  clear();
  return {};
}

void CardDuelRecord::clear() {
  collection_.clear();
  deck_.reset();
  stats_ = {};
}

bool CardDuelRecord::addCard(duel::CardId card) {
  std::uint8_t& count = collection_[card];
  if (count >= MaxCopies) {
    return false;
  }
  ++count;
  return true;
}

void CardDuelRecord::removeCards(duel::CardId card, std::uint8_t count) {
  const auto held = collection_.find(card);
  if (held == collection_.end()) {
    return;
  }
  if (held->second <= count) {
    collection_.erase(held);
    return;
  }
  held->second = static_cast<std::uint8_t>(held->second - count);
}

CardDuelAdapter::CardDuelAdapter(CardDuelAdapterDesc desc)
    : SectionSystem({.section = duel::CardDuelSectionName, .read = &duel::parseCardDuelRules}),
      desc_{desc} {}

core::Result<void> CardDuelAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, record_, game::save::MigrationChain{});
}

core::Result<void> CardDuelAdapter::startNewGame(GameSession& /*session*/) {
  record_.clear();
  return {};
}

const duel::CardDuelData* CardDuelAdapter::data() {
  if (!dataRead_ && desc_.files != nullptr) {
    dataRead_ = true;
    auto loaded = duel::loadCardDuelData(*desc_.files);
    if (!loaded) {
      core::logWarning("[card_duel] the card pack does not read: {}", loaded.error().message);
    } else if (*loaded) {
      data_ = std::move(**loaded);
      core::logInfo("[card_duel] card pack: {} cards, {} decks", data_->cards().size(),
                    data_->decks().size());
    }
  }
  return data_ && rules() != nullptr ? &*data_ : nullptr;
}

core::Result<CardDuelDeck> CardDuelAdapter::playerDeck() {
  const duel::CardDuelData* pack = data();
  if (pack == nullptr) {
    return core::fail("card duel: no card pack");
  }
  if (record_.deck()) {
    const auto& deck = *record_.deck();
    if (std::ranges::all_of(deck, [pack](duel::CardId id) { return pack->card(id) != nullptr; })) {
      return deck;
    }
    core::logWarning(
        "[card_duel] the save's deck names cards the pack lacks; the starter deck plays");
  }
  auto starter = deckOf(*pack, rules()->starterDeck);
  if (!starter) {
    return std::unexpected{starter.error()};
  }
  if (!record_.deck()) {
    for (const duel::CardId card : starter->cards) {
      record_.addCard(card);
    }
    record_.setDeck(starter->cards);
  }
  return starter->cards;
}

core::Result<duel::MatchSetup> CardDuelAdapter::setupFor(CardDuelMode mode, std::uint64_t seed) {
  const duel::CardDuelData* pack = data();
  if (pack == nullptr) {
    return core::fail("card duel: no card pack");
  }
  auto mine = playerDeck();
  if (!mine) {
    return std::unexpected{mine.error()};
  }
  const duel::CardDuelRules& rules = *this->rules();
  std::uint16_t opponent = rules.practiceDeck;
  std::uint8_t skill = rules.practiceSkill;
  if (const auto level = trainingLevel(mode)) {
    const duel::TrainingLevel& training = rules.training.at(*level);
    ruleset::Random draw{seed};
    const auto span = static_cast<std::int32_t>(training.lastDeck - training.firstDeck + 1);
    opponent = static_cast<std::uint16_t>(training.firstDeck + draw.below(span));
    skill = training.skill;
  } else if (mode != CardDuelMode::Practice) {
    return core::fail("card duel: that mode plays no duel");
  }
  auto theirs = deckOf(*pack, opponent);
  if (!theirs) {
    return std::unexpected{theirs.error()};
  }
  duel::MatchSetup setup;
  setup.duel.seed = seed;
  setup.duel.sides = {
      duel::DuelSide{.deck = *mine, .style = {}, .partners = {}, .deckId = std::nullopt},
      duel::sideOf(*theirs)};
  setup.human = 0;
  setup.skill = duel::skillTier(skill);
  core::logInfo("[card_duel] mode {}: the save's deck against deck {} at skill {}",
                static_cast<int>(mode), opponent, skill);
  return setup;
}

core::Result<CardDuelReward> CardDuelAdapter::finish(CardDuelMode mode, duel::MatchResult result) {
  CardDuelReward reward;
  if (result == duel::MatchResult::Playing) {
    reward.answer = CardDuelAnswer::Left;
  } else {
    const bool won = result == duel::MatchResult::Won;
    reward.answer = won ? CardDuelAnswer::Won : CardDuelAnswer::Lost;
    CardDuelStats& stats = record_.stats();
    ++stats.duels;
    stats.wins += won ? 1U : 0U;
    stats.practiceDone = stats.practiceDone || (won && mode == CardDuelMode::Practice);
    const auto level = trainingLevel(mode);
    if (won && level && rules() != nullptr) {
      ++stats.trainingWins.at(*level);
      reward.bits = rules()->training.at(*level).bits;
    }
  }
  if (reward.bits > 0 && desc_.inventory != nullptr) {
    desc_.inventory->inventory().addMoney(reward.bits);
  }
  core::logInfo("[card_duel] mode {} over: answer {}, {} bits", static_cast<int>(mode),
                static_cast<int>(reward.answer), reward.bits);
  if (auto written = answer(reward.answer); !written) {
    return std::unexpected{written.error()};
  }
  return reward;
}

core::Result<void> CardDuelAdapter::answer(CardDuelAnswer value) {
  if (desc_.story == nullptr || rules() == nullptr) {
    return {};
  }
  return desc_.story->state().setVariable(static_cast<std::int32_t>(rules()->resultVariable),
                                          static_cast<std::int32_t>(value));
}

} // namespace dwe::session
