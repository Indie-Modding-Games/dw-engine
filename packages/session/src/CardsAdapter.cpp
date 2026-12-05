#include <CardsAdapter.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <SaveSections.hpp>
#include <StoryAdapter.hpp>

#include <string>
#include <utility>

#include "cards_messages.hpp"

namespace dwe::session {

namespace {

// showCardTextbox: PSTAT_249 holds the card's Digimon for the pack's line.
constexpr std::int32_t PackDigimonVariable = 249;

} // namespace

CardsAdapter::CardsAdapter(StoryAdapter& story, std::optional<assets::CardTable> table,
                           const assets::DigimonTable* digimon)
    : story_{&story}, table_{std::move(table)} {
  setDigimon(digimon);
}

void CardsAdapter::setDigimon(const assets::DigimonTable* digimon) {
  digimonNumbers_.clear();
  if (!table_) {
    return;
  }
  for (const assets::CardEntry& card : table_->cards) {
    if (card.index < 0) {
      continue;
    }
    if (std::cmp_greater_equal(card.index, digimonNumbers_.size())) {
      digimonNumbers_.resize(static_cast<std::size_t>(card.index) + 1);
    }
    const assets::DigimonRow* row = digimon != nullptr ? digimon->find(card.digimon) : nullptr;
    if (row != nullptr) {
      digimonNumbers_[static_cast<std::size_t>(card.index)] = row->index;
    }
  }
}

ruleset::SectionChecks CardsAdapter::sectionChecks() const {
  return {{std::string{game::inventory::CardsSectionName},
           [](const ruleset::Section& section) -> core::Result<void> {
             auto rules = game::inventory::parseCardRules(section);
             if (!rules) {
               return std::unexpected{rules.error()};
             }
             return {};
           }}};
}

core::Result<void> CardsAdapter::readRules(const ruleset::Ruleset& rules) {
  const ruleset::Section* section = rules.section(game::inventory::CardsSectionName);
  if (section == nullptr || !table_) {
    core::logDebug("{}", cards_messages::NoCards);
    cards_.drop();
    return {};
  }
  auto read = game::inventory::parseCardRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  cards_.setRules(std::move(*read), *table_);
  return {};
}

core::Result<void> CardsAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{cards_messages::SaveName}, cards_, game::save::MigrationChain{});
}

core::Result<void> CardsAdapter::startNewGame(GameSession& /*session*/) {
  cards_.clear();
  return {};
}

std::int32_t CardsAdapter::packDraws() const {
  const game::inventory::CardCollection* collection = cards_.collection();
  return collection != nullptr ? collection->rules().pack.draws : 0;
}

std::optional<PackCard> CardsAdapter::drawPackCard(ruleset::Random& random) {
  game::inventory::CardCollection* collection = cards_.collection();
  if (collection == nullptr) {
    return std::nullopt;
  }
  const std::optional<game::inventory::DrawnCard> drawn = collection->drawPackCard(random);
  if (!drawn) {
    return std::nullopt;
  }
  const auto card = static_cast<std::size_t>(drawn->card);
  const std::optional<std::int32_t> digimon =
      card < digimonNumbers_.size() ? digimonNumbers_[card] : std::nullopt;
  if (digimon) {
    if (auto set =
            story_->state().setVariable(PackDigimonVariable, static_cast<std::uint8_t>(*digimon));
        !set) {
      core::logWarning("{}", core::formatMessage(cards_messages::DigimonNotSet, PackDigimonVariable,
                                                 drawn->card, set.error().message));
    }
  }
  return PackCard{.card = drawn->card, .line = drawn->line, .copiesBefore = drawn->copiesBefore};
}

namespace {

core::Result<void> changeCopy(game::inventory::CardCollection* collection, std::int32_t card,
                              bool gives) {
  if (collection == nullptr) {
    core::logDebug("[port:cards] {} card {}: no cards, nothing", gives ? "give_card" : "take_card",
                   card);
    return {};
  }
  if (!(gives ? collection->giveCopy(card) : collection->takeCopy(card))) {
    return core::fail(core::formatMessage(cards_messages::NoSuchCard, card));
  }
  return {};
}

} // namespace

core::Result<void> CardsAdapter::giveCopy(std::int32_t card) {
  return changeCopy(cards_.collection(), card, true);
}

core::Result<void> CardsAdapter::takeCopy(std::int32_t card) {
  return changeCopy(cards_.collection(), card, false);
}

std::int32_t CardsAdapter::copies(std::int32_t card) const {
  const game::inventory::CardCollection* collection = cards_.collection();
  return collection != nullptr ? collection->copies(card) : 0;
}

std::vector<game::inventory::HeldCard> CardsAdapter::heldCards() const {
  const game::inventory::CardCollection* collection = cards_.collection();
  return collection != nullptr ? collection->heldCards() : std::vector<game::inventory::HeldCard>{};
}

} // namespace dwe::session
