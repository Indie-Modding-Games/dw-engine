#include "CardEffectTexts.hpp"

#include <CardDuelCards.hpp>
#include <CardDuelLoader.hpp>
#include <CardEffectWords.hpp>
#include <CoreLog.hpp>
#include <LocalizationTextCase.hpp>

#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dwe::app {

namespace {

namespace duel = game::card_duel;
using localization::TextArgument;

constexpr std::string_view CardTexts = "duel_cards";
constexpr std::string_view CardTextBlock = "card_text";

std::string cardTextKey(duel::CardId card) {
  return localization::gameTextKey(CardTexts, CardTextBlock, card);
}

// Writes one language with its own words only.
struct EffectWriter {
  const assets::TextTable& texts;
  std::string_view language;

  [[nodiscard]] std::optional<std::string> text(std::string_view key,
                                                const std::vector<TextArgument>& words) const {
    const auto found = texts.find(key);
    if (found == texts.end()) {
      return std::nullopt;
    }
    return localization::formatText(found->second, words, language);
  }

  [[nodiscard]] std::optional<std::string> word(const duel::EffectWord& word) const {
    switch (word.kind) {
    case duel::EffectWordKind::Number:
      return std::to_string(word.value);
    case duel::EffectWordKind::Colour:
      return text(std::format("card_duel.specialty.{}", word.value), {});
    case duel::EffectWordKind::Attack:
      return text(std::format("card_duel.attack.{}", word.value), {});
    case duel::EffectWordKind::Level:
      return text(std::format("card_duel.level.{}", word.value), {});
    }
    return std::nullopt;
  }

  [[nodiscard]] std::optional<std::string> phrase(const duel::EffectPhrase& phrase) const {
    std::vector<TextArgument> words;
    for (const duel::EffectWord& one : phrase.words) {
      auto value = word(one);
      if (!value) {
        return std::nullopt;
      }
      words.push_back({.name = one.name, .value = std::move(*value)});
    }
    return text(std::format("card_effect.{}", phrase.key), words);
  }

  // The text with its first letter in capitals.
  [[nodiscard]] std::string sentence(std::string text) const {
    std::size_t letter = text.empty() ? 0 : 1;
    while (letter < text.size() && (static_cast<unsigned char>(text[letter]) & 0xC0U) == 0x80U) {
      ++letter;
    }
    return localization::upperCase(text.substr(0, letter), language) + text.substr(letter);
  }

  [[nodiscard]] std::optional<std::string> effect(const duel::EffectSaying& saying) const {
    std::optional<std::string> whole;
    if (saying.when) {
      whole = phrase(*saying.when);
      if (!whole) {
        return std::nullopt;
      }
      whole = sentence(std::move(*whole));
    }
    bool first = true;
    for (const duel::EffectPhrase& one : saying.effects) {
      auto next = phrase(one);
      if (!next) {
        return std::nullopt;
      }
      if (!whole) {
        whole = sentence(std::move(*next));
      } else if (first) {
        whole = saying.costs
                    ? text("card_effect.join.cost", {{"cost", *whole}, {"effect", *next}})
                    : text("card_effect.join.when", {{"condition", *whole}, {"effect", *next}});
      } else if (saying.when) {
        whole = text("card_effect.join.and", {{"first", *whole}, {"second", *next}});
      } else {
        whole = text("card_effect.join.next",
                     {{"first", *whole}, {"second", sentence(std::move(*next))}});
      }
      if (!whole) {
        return std::nullopt;
      }
      first = false;
    }
    return whole ? text("card_effect.join.end", {{"text", *whole}}) : std::nullopt;
  }
};

} // namespace

assets::TextTable cardEffectTexts(const duel::CardDuelData& data, const assets::TextTable& texts,
                                  std::string_view language) {
  const EffectWriter writer{.texts = texts, .language = language};
  assets::TextTable written;
  for (const duel::CardDef& card : data.cards()) {
    const auto saying = card.kind == duel::CardKind::Evolve ? duel::sayEffect(card.evolve)
                                                            : duel::sayEffect(card.support);
    if (!saying) {
      continue;
    }
    if (auto text = writer.effect(*saying)) {
      written.emplace(cardTextKey(card.id), std::move(*text));
    }
  }
  return written;
}

void writeCardEffects(localization::Catalog& catalog, const assets::VirtualFileSystem& files) {
  auto data = duel::loadCardDuelData(files);
  if (!data) {
    core::logWarning("card duel: {}", data.error().message);
    return;
  }
  if (!*data) {
    return;
  }
  auto ownEnglish = duel::loadOwnEnglishCards(files);
  if (!ownEnglish) {
    core::logWarning("card duel: {}", ownEnglish.error().message);
    ownEnglish.emplace();
  }
  auto cards = std::make_shared<const duel::CardDuelData>(std::move(**data));
  catalog.writeTexts([cards, own = std::move(*ownEnglish)](const assets::TextTable& texts,
                                                           std::string_view language) {
    localization::WrittenTexts written{.missing = cardEffectTexts(*cards, texts, language),
                                       .replacing = {}};
    if (language == localization::FallbackLanguage) {
      for (const duel::CardId card : own) {
        written.replacing.insert(written.missing.extract(cardTextKey(card)));
      }
    }
    return written;
  });
}

} // namespace dwe::app
