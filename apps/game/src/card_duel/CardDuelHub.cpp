#include "CardDuelHub.hpp"

#include <AssetId.hpp>
#include <CardDuelLoader.hpp>
#include <CoreLog.hpp>
#include <Ruleset.hpp>
#include <RulesetRandom.hpp>
#include <VirtualFileSystem.hpp>

#include <chrono>
#include <string>
#include <variant>

#include "CardDuelScreen.hpp"
#include "card_deck/CardDeckScreen.hpp"

namespace dwe::app {
namespace {

namespace duel = game::card_duel;

bool hasCards(const assets::VirtualFileSystem& files) {
  const auto id = assets::AssetId::parse("duel/cards");
  return id && files.resolve(*id) != nullptr;
}

template <class Rules>
core::Result<Rules> rulesOf(const ruleset::Ruleset& rules, std::string_view name,
                            core::Result<Rules> (*parse)(const ruleset::Section&)) {
  return rules.requireSection(name).and_then(
      [&](const ruleset::Section* section) { return parse(*section); });
}

} // namespace

void CardDuelHub::publish() {
  deps_.ui.setSetting(CardDuelHubCardsSetting, hasCards(deps_.files));
  deps_.ui.setSetting(CardDuelHubNewSetting, deps_.screen.guideDue());
}

void CardDuelHub::onAction(const ui::UiValue& value) {
  if (const auto* action = std::get_if<std::string>(&value)) {
    act(*action);
  }
}

void CardDuelHub::act(std::string_view action) {
  if (deps_.screen.active() || deps_.builder.active() || !load()) {
    return;
  }
  if (action == "duel") {
    startDuel();
  } else if (action == "lesson") {
    startLesson();
  } else if (action == "help") {
    deps_.screen.showGuide(*data_, look());
  } else if (action == "deck") {
    openDecks();
  }
  publish();
}

// A UI with no builder shows the starter deck, as it did before there was one.
void CardDuelHub::openDecks() {
  if (decks_ && deps_.builder.open(*decks_, deps_.files)) {
    return;
  }
  if (const duel::DeckDef* deck = data_->deck(rules_->starterDeck)) {
    deps_.screen.showDeck(*data_, deck->cards, look());
  }
}

bool CardDuelHub::load() {
  if (loaded_) {
    return data_ && rules_;
  }
  loaded_ = true;
  auto data = duel::loadCardDuelData(deps_.files);
  if (!data || !*data) {
    core::logWarning("[card_duel] hub: no card pack{}", data ? "" : ": " + data.error().message);
    return false;
  }
  const auto rules = ruleset::loadRuleset(deps_.files, deps_.ruleset);
  const auto parsed = rules.and_then([](const ruleset::Ruleset& read) {
    return rulesOf(read, duel::CardDuelSectionName, &duel::parseCardDuelRules);
  });
  if (!parsed) {
    core::logWarning("[card_duel] hub: {}", parsed.error().message);
    return false;
  }
  data_ = std::move(**data);
  rules_ = *parsed;
  const duel::DeckDef* starter = data_->deck(rules_->starterDeck);
  auto deckRules = rulesOf(*rules, duel::CardDeckSectionName, &duel::parseCardDeckRules);
  if (starter != nullptr && deckRules) {
    decks_.emplace(*data_, std::move(*deckRules), starter->cards, deps_.decksFile);
  }
  if (auto lesson = rulesOf(*rules, duel::CardLessonSectionName, &duel::parseCardLesson)) {
    lesson_ = std::move(*lesson);
  } else {
    core::logWarning("[card_duel] hub: {}", lesson.error().message);
  }
  return true;
}

CardDuelLook CardDuelHub::look(const duel::MatchSetup* setup) const {
  CardDuelLook look = setup != nullptr ? cardDuelLook(deps_.files, *data_, *setup)
                                       : cardDuelLook(deps_.files, *data_);
  look.guide = rules_->guide;
  return look;
}

void CardDuelHub::startLesson() {
  if (!lesson_) {
    return;
  }
  const auto started =
      duel::lessonMatch(*lesson_, *data_).and_then([&](const duel::MatchSetup& setup) {
        return deps_.screen.startDuel(*data_, setup, look(&setup), &*lesson_);
      });
  if (!started) {
    core::logWarning("[card_duel] hub: lesson: {}", started.error().message);
  }
}

// The deck in use against a deck of the training levels, at the middle level's skill.
void CardDuelHub::startDuel() {
  const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
  const std::uint64_t seed = deps_.seed.value_or(static_cast<std::uint64_t>(now)) + duels_++;
  const duel::TrainingLevel& easiest = rules_->training.front();
  const duel::TrainingLevel& hardest = rules_->training.back();
  ruleset::Random draw{seed};
  const auto span = static_cast<std::int32_t>(hardest.lastDeck - easiest.firstDeck + 1);
  const auto opponent = static_cast<std::uint16_t>(easiest.firstDeck + draw.below(span));
  const duel::DeckDef* mine = data_->deck(rules_->starterDeck);
  const duel::DeckDef* theirs = data_->deck(opponent);
  if (mine == nullptr || theirs == nullptr) {
    core::logWarning("[card_duel] hub: the pack lacks deck {} or {}", rules_->starterDeck,
                     opponent);
    return;
  }
  duel::MatchSetup setup;
  setup.duel.seed = seed;
  setup.duel.sides = {duel::sideOf(*mine), duel::sideOf(*theirs)};
  setup.duel.sides[0].style = {};
  if (decks_) {
    setup.duel.sides[0].deck = decks_->playing();
    setup.duel.sides[0].deckId.reset();
  }
  setup.human = 0;
  setup.skill = duel::skillTier(rules_->training.at(1).skill);
  core::logInfo("[card_duel] hub: quick duel against deck {}", opponent);
  if (auto started = deps_.screen.startDuel(*data_, setup, look(&setup)); !started) {
    core::logWarning("[card_duel] hub: {}", started.error().message);
  }
}

} // namespace dwe::app
