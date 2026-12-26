#include <AssetsReadById.hpp>
#include <CardDuelLoader.hpp>
#include <CoreMessage.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <string>

namespace dwe::game::card_duel {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view CardsContext = "duel/cards.yaml";
constexpr std::string_view DecksContext = "duel/decks.yaml";
constexpr std::string_view AiContext = "duel/ai.yaml";
constexpr std::string_view TextsContext = "duel/texts.yaml";
constexpr std::uint8_t CrossEffectCount = 16;

template <std::integral T>
T bounded(YamlReader& reader, const YamlNode& mapping, std::string_view key, std::int64_t limit) {
  const YamlNode& node = reader.field(mapping, key);
  const auto value = reader.integer<T>(node);
  if (reader.ok() && (value < 0 || value >= limit)) {
    reader.fail(node, core::formatMessage("{} must be from 0 to {}", key, limit - 1));
  }
  return value;
}

template <std::size_t N>
std::array<EffectOperand, N> readOperands(YamlReader& reader, const YamlNode& mapping) {
  std::array<EffectOperand, N> operands{};
  const auto items = reader.sequence(reader.field(mapping, "operands"), "operands", N);
  for (std::size_t i = 0; i < items.size(); ++i) {
    const auto pair = reader.sequence(items[i], "an operand", 2);
    if (pair.size() == 2) {
      operands[i] = {.source = reader.integer<std::uint8_t>(pair[0]),
                     .value = reader.integer<std::int16_t>(pair[1])};
    }
  }
  return operands;
}

template <std::size_t N>
std::array<std::uint8_t, N> readOps(YamlReader& reader, const YamlNode& mapping) {
  std::array<std::uint8_t, N> ops{};
  const auto items = reader.sequence(reader.field(mapping, "ops"), "ops", N);
  for (std::size_t i = 0; i < items.size(); ++i) {
    ops[i] = reader.integer<std::uint8_t>(items[i]);
  }
  return ops;
}

EffectScript readSupport(YamlReader& reader, const YamlNode& card) {
  EffectScript script;
  const YamlNode& support = reader.field(card, "support");
  if (!reader.expectKeys(support, "a support effect", {"priority", "conditions", "actions"})) {
    return script;
  }
  script.priority = bounded<std::uint8_t>(reader, support, "priority", 4);
  const auto conditions = reader.sequence(reader.field(support, "conditions"), "conditions");
  const auto actions = reader.sequence(reader.field(support, "actions"), "actions");
  if (conditions.size() > MaxConditions || actions.size() > MaxActions) {
    reader.fail(support, "a support effect has at most 2 conditions and 3 actions");
  }
  for (const YamlNode& node : conditions) {
    if (reader.expectKeys(node, "a condition", {"operands", "ops", "compare"})) {
      script.conditions.push_back(
          {.operands = readOperands<ConditionOperands>(reader, node),
           .ops = readOps<ConditionOps>(reader, node),
           .compare = reader.integer<std::uint8_t>(reader.field(node, "compare"))});
    }
  }
  for (const YamlNode& node : actions) {
    if (reader.expectKeys(node, "an action", {"kind", "operands", "ops"})) {
      script.actions.push_back({.kind = reader.integer<std::uint8_t>(reader.field(node, "kind")),
                                .operands = readOperands<ActionOperands>(reader, node),
                                .ops = readOps<ActionOps>(reader, node)});
    }
  }
  return script;
}

CreatureStats readCreature(YamlReader& reader, const YamlNode& card) {
  CreatureStats stats;
  stats.specialty = bounded<std::uint8_t>(reader, card, "specialty", SpecialtyCount);
  stats.level = static_cast<Level>(bounded<std::uint8_t>(reader, card, "level", LevelCount));
  stats.evolveCost = reader.integer<std::int16_t>(reader.field(card, "evolve_cost"));
  stats.pointValue = reader.integer<std::int16_t>(reader.field(card, "point_value"));
  stats.hp = reader.integer<std::int16_t>(reader.field(card, "hp"));
  const auto attacks = reader.sequence(reader.field(card, "attacks"), "attacks", AttackCount);
  for (std::size_t i = 0; i < attacks.size(); ++i) {
    stats.attacks[i] = reader.integer<std::int16_t>(attacks[i]);
  }
  stats.crossEffect = bounded<std::uint8_t>(reader, card, "cross_effect", CrossEffectCount);
  return stats;
}

CardDef readCard(YamlReader& reader, const YamlNode& node) {
  CardDef card;
  const YamlNode* kindNode = node.isMapping() ? node.find("kind") : nullptr;
  const std::string kind = kindNode != nullptr ? reader.text(*kindNode) : std::string{};
  if (kind == "creature") {
    reader.expectKeys(node, "a creature card",
                      {"id", "kind", "reward_rank", "specialty", "level", "evolve_cost",
                       "point_value", "hp", "attacks", "cross_effect", "support"});
    card.kind = CardKind::Creature;
    card.creature = readCreature(reader, node);
    card.support = readSupport(reader, node);
  } else if (kind == "option") {
    reader.expectKeys(node, "an option card", {"id", "kind", "reward_rank", "support"});
    card.kind = CardKind::Option;
    card.support = readSupport(reader, node);
  } else if (kind == "evolve") {
    reader.expectKeys(node, "an evolve card", {"id", "kind", "reward_rank", "evolve_effect"});
    card.kind = CardKind::Evolve;
    card.evolve =
        static_cast<EvolveEffect>(bounded<std::uint8_t>(reader, node, "evolve_effect", 8));
  } else {
    reader.fail(node, "a card's kind is creature, option or evolve");
    return card;
  }
  card.id = reader.integer<CardId>(reader.field(node, "id"));
  card.rewardRank = reader.integer<std::uint8_t>(reader.field(node, "reward_rank"));
  return card;
}

DeckDef readDeck(YamlReader& reader, const YamlNode& node) {
  DeckDef deck;
  if (!reader.expectKeys(
          node, "a deck",
          {"id", "cards", "cpu_style", "stage", "stage_arg", "prize_pack", "partner_armor"})) {
    return deck;
  }
  deck.id = reader.integer<std::uint16_t>(reader.field(node, "id"));
  const auto cards = reader.sequence(reader.field(node, "cards"), "cards", DeckSize);
  for (std::size_t i = 0; i < cards.size(); ++i) {
    deck.cards[i] = reader.integer<CardId>(cards[i]);
  }
  const YamlNode& style = reader.field(node, "cpu_style");
  if (reader.expectKeys(style, "a cpu style", {"place", "attack", "redraw", "support"})) {
    deck.style = {.place = bounded<std::uint8_t>(reader, style, "place", 4),
                  .attack = bounded<std::uint8_t>(reader, style, "attack", 4),
                  .redraw = bounded<std::uint8_t>(reader, style, "redraw", 4),
                  .support = bounded<std::uint8_t>(reader, style, "support", 4)};
  }
  deck.stage = reader.integer<std::uint8_t>(reader.field(node, "stage"));
  deck.stageArg = reader.integer<std::uint8_t>(reader.field(node, "stage_arg"));
  deck.prizePack = reader.integer<std::uint8_t>(reader.field(node, "prize_pack"));
  deck.partnerArmor = reader.integer<std::uint8_t>(reader.field(node, "partner_armor"));
  return deck;
}

std::vector<CardId> cardList(YamlReader& reader, const YamlNode& root, std::string_view key) {
  return assets::integers<CardId>(reader, root, key);
}

bool knownCards(const CardDuelData& data, std::span<const CardId> ids) {
  return std::ranges::all_of(ids, [&data](CardId id) { return data.card(id) != nullptr; });
}

} // namespace

core::Result<std::vector<CardDef>> parseDuelCards(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, CardsContext, "the duel cards", {"cards"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  std::vector<CardDef> cards;
  for (const YamlNode& node : reader.sequence(reader.field(root, "cards"), "cards")) {
    cards.push_back(readCard(reader, node));
  }
  return reader.finish(std::move(cards), CardsContext);
}

core::Result<std::vector<DeckDef>> parseDuelDecks(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, DecksContext, "the duel decks", {"decks"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  std::vector<DeckDef> decks;
  for (const YamlNode& node : reader.sequence(reader.field(root, "decks"), "decks")) {
    decks.push_back(readDeck(reader, node));
  }
  return reader.finish(std::move(decks), DecksContext);
}

core::Result<AiCardLists> parseDuelAiLists(std::string_view yaml) {
  auto document = assets::readYamlDocument(
      yaml, AiContext, "the duel computer lists",
      {"voiding_cards", "pile_effect_cards", "revive_cards", "recovery_cards"},
      {"pile_effect_min_discard"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  AiCardLists lists{.voiding = cardList(reader, root, "voiding_cards"),
                    .pileEffect = cardList(reader, root, "pile_effect_cards"),
                    .revive = cardList(reader, root, "revive_cards"),
                    .recovery = cardList(reader, root, "recovery_cards"),
                    .pileEffectMinDiscard = {}};
  if (const YamlNode* minimums = root.find("pile_effect_min_discard")) {
    for (const YamlNode& item : reader.sequence(*minimums, "pile_effect_min_discard")) {
      const auto pair = reader.sequence(item, "a minimum", 2);
      if (pair.size() == 2) {
        lists.pileEffectMinDiscard.emplace_back(reader.integer<CardId>(pair[0]),
                                                reader.integer<std::int32_t>(pair[1]));
      }
    }
  }
  return reader.finish(std::move(lists), AiContext);
}

core::Result<std::vector<CardId>> parseOwnEnglishCards(std::string_view yaml) {
  auto document = assets::readYamlDocument(yaml, TextsContext, "the duel texts", {"own_english"});
  if (!document) {
    return std::unexpected{document.error()};
  }
  auto& [root, reader] = *document;
  return reader.finish(cardList(reader, root, "own_english"), TextsContext);
}

core::Result<CardDuelData> makeCardDuelData(std::vector<CardDef> cards, std::vector<DeckDef> decks,
                                            AiCardLists ai) {
  CardDuelData data{std::move(cards), std::move(decks), std::move(ai)};
  for (const DeckDef& deck : data.decks()) {
    if (!knownCards(data, deck.cards)) {
      return core::fail(core::formatMessage("{}: deck {} names a card that duel/cards.yaml lacks",
                                            DecksContext, deck.id));
    }
  }
  const AiCardLists& lists = data.ai();
  for (const auto* list : {&lists.voiding, &lists.pileEffect, &lists.revive, &lists.recovery}) {
    if (!knownCards(data, *list)) {
      return core::fail(core::formatMessage("{}: a list names an unknown card", AiContext));
    }
  }
  return data;
}

core::Result<std::optional<CardDuelData>> loadCardDuelData(const assets::VirtualFileSystem& vfs) {
  auto cardsId = assets::AssetId::parse(CardsAssetId);
  if (!cardsId) {
    return std::unexpected{cardsId.error()};
  }
  if (vfs.resolve(*cardsId) == nullptr) {
    return std::optional<CardDuelData>{};
  }
  auto cardsText = assets::readDocumentText(vfs, CardsAssetId);
  auto decksText = assets::readDocumentText(vfs, DecksAssetId);
  auto aiText = assets::readDocumentText(vfs, AiListsAssetId);
  for (const auto* text : {&cardsText, &decksText, &aiText}) {
    if (!*text) {
      return std::unexpected{text->error()};
    }
  }
  auto cards = parseDuelCards(*cardsText);
  auto decks = parseDuelDecks(*decksText);
  auto ai = parseDuelAiLists(*aiText);
  if (!cards || !decks || !ai) {
    return std::unexpected{!cards ? cards.error() : !decks ? decks.error() : ai.error()};
  }
  auto data = makeCardDuelData(std::move(*cards), std::move(*decks), std::move(*ai));
  if (!data) {
    return std::unexpected{data.error()};
  }
  return std::optional<CardDuelData>{std::move(*data)};
}

core::Result<std::vector<CardId>> loadOwnEnglishCards(const assets::VirtualFileSystem& vfs) {
  auto id = assets::AssetId::parse(TextsAssetId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (vfs.resolve(*id) == nullptr) {
    return std::vector<CardId>{};
  }
  auto text = assets::readDocumentText(vfs, TextsAssetId);
  return text ? parseOwnEnglishCards(*text) : std::unexpected{text.error()};
}

} // namespace dwe::game::card_duel
