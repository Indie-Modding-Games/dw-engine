#include "DuelYaml.hpp"

#include <AssetId.hpp>

#include <array>
#include <format>
#include <utility>

#include "YamlScalars.hpp"
#include "asset_names.hpp"

namespace dwe::dwx::duel_yaml {

namespace {

namespace duel = formats::duel;
using core::YamlNode;
using yaml::number;
using yaml::numberPair;
using yaml::quoted;

constexpr std::string_view Language = "en";
// A text's lines are joined with the tag the text catalog turns into a line break.
constexpr std::string_view LineBreak = "{br}";
constexpr std::array StyleKeys{"place", "attack", "redraw", "support"};

template <typename Range>
YamlNode numbers(const Range& values) {
  YamlNode list = YamlNode::sequence();
  for (const auto value : values) {
    list.append(number(value));
  }
  return list;
}

template <typename Range>
YamlNode operandPairs(const Range& operands) {
  YamlNode list = YamlNode::sequence();
  for (const duel::EffectOperand& operand : operands) {
    list.append(numberPair(operand.source, operand.value));
  }
  return list;
}

// A list of the items, each turned into a node, under one key.
template <typename Range, typename Node>
YamlNode listDocument(std::string_view key, const Range& items, Node node) {
  YamlNode list = YamlNode::sequence();
  for (const auto& item : items) {
    list.append(node(item));
  }
  YamlNode root = YamlNode::mapping();
  root.set(std::string{key}, std::move(list));
  return root;
}

YamlNode conditionNode(const duel::EffectCondition& condition) {
  YamlNode node = YamlNode::mapping();
  node.set("operands", operandPairs(condition.operands));
  node.set("ops", numbers(condition.ops));
  node.set("compare", number(condition.compare));
  return node;
}

YamlNode actionNode(const duel::EffectAction& action) {
  YamlNode node = YamlNode::mapping();
  node.set("kind", number(action.kind));
  node.set("operands", operandPairs(action.operands));
  node.set("ops", numbers(action.ops));
  return node;
}

YamlNode supportNode(const duel::Card& card) {
  YamlNode support = YamlNode::mapping();
  support.set("priority", number(card.supportIcon));
  YamlNode conditions = YamlNode::sequence();
  for (const duel::EffectCondition& condition : card.effect.conditions) {
    conditions.append(conditionNode(condition));
  }
  support.set("conditions", std::move(conditions));
  YamlNode actions = YamlNode::sequence();
  for (const duel::EffectAction& action : card.effect.actions) {
    actions.append(actionNode(action));
  }
  support.set("actions", std::move(actions));
  return support;
}

void setCreature(YamlNode& node, const duel::Card& card) {
  node.set("specialty", number(card.specialty));
  node.set("level", number(card.level));
  node.set("evolve_cost", number(card.dpCost));
  node.set("point_value", number(card.dpBonus));
  node.set("hp", number(card.hp));
  YamlNode attacks = YamlNode::sequence();
  for (const duel::CardAttack& attack : card.attacks) {
    attacks.append(number(attack.power));
  }
  node.set("attacks", std::move(attacks));
  node.set("cross_effect", number(card.crossEffect));
  node.set("support", supportNode(card));
}

YamlNode cardNode(const duel::Card& card) {
  YamlNode node = YamlNode::mapping();
  node.set("id", number(card.id));
  node.set("kind", YamlNode::scalar(std::string{duel::cardKindName(card.kind)}));
  node.set("reward_rank", number(card.rewardRank));
  switch (card.kind) {
  case duel::CardKind::Creature:
    setCreature(node, card);
    break;
  case duel::CardKind::Option:
    node.set("support", supportNode(card));
    break;
  case duel::CardKind::Evolve:
    node.set("evolve_effect", number(card.evolveEffect));
    break;
  }
  return node;
}

YamlNode deckNode(const duel::Deck& deck) {
  YamlNode node = YamlNode::mapping();
  node.set("id", number(deck.index));
  node.set("cards", numbers(deck.cards));
  YamlNode style = YamlNode::mapping();
  for (std::size_t i = 0; i < StyleKeys.size(); ++i) {
    style.set(StyleKeys[i], number(deck.cpuStyle[i]));
  }
  node.set("cpu_style", std::move(style));
  node.set("stage", number(deck.stage));
  node.set("stage_arg", number(deck.stageArg));
  node.set("prize_pack", number(deck.prizePack));
  node.set("partner_armor", number(deck.partnerArmor));
  return node;
}

std::string cardText(const duel::Card& card) {
  std::size_t lines = card.text.size();
  while (lines > 0 && card.text[lines - 1].empty()) {
    --lines;
  }
  std::string text;
  for (std::size_t i = 0; i < lines; ++i) {
    if (i > 0) {
      text += LineBreak;
    }
    text += duel::taggedText(card.text[i]);
  }
  return text;
}

} // namespace

void TextTable::add(std::string_view block, std::size_t index, std::string_view raw) {
  addTagged(block, index, duel::taggedText(raw));
}

void TextTable::addTagged(std::string_view block, std::size_t index, std::string tagged) {
  if (!tagged.empty()) {
    texts_.emplace(std::format("{}.{:04}", block, index), std::move(tagged));
  }
}

YamlNode TextTable::node() const {
  YamlNode table = YamlNode::mapping();
  for (const auto& [key, text] : texts_) {
    table.set(key, quoted(text));
  }
  return table;
}

YamlNode cardsDocument(const duel::CardTable& cards) {
  return listDocument("cards", cards.cards, cardNode);
}

YamlNode decksDocument(const duel::DeckTable& decks) {
  return listDocument("decks", decks.decks, deckNode);
}

TextTable cardTexts(const duel::CardTable& cards, const duel::DeckTable& decks) {
  TextTable table;
  for (const duel::Card& card : cards.cards) {
    table.add("card_name", card.id, card.name);
    if (card.kind == duel::CardKind::Creature) {
      for (std::size_t i = 0; i < card.attacks.size(); ++i) {
        table.add(std::format("card_attack_{}", i), card.id, card.attacks[i].name);
      }
    }
    table.addTagged("card_text", card.id, cardText(card));
  }
  for (const duel::Deck& deck : decks.decks) {
    table.add("deck_name", deck.index, deck.name);
    table.add("deck_owner", deck.index, deck.owner);
  }
  return table;
}

YamlNode aiDocument(const duel::DuelBattleTables& tables) {
  YamlNode ai = YamlNode::mapping();
  ai.set("voiding_cards", numbers(tables.voidingCards));
  ai.set("pile_effect_cards", numbers(tables.pileEffectCards));
  ai.set("revive_cards", numbers(tables.reviveCards));
  ai.set("recovery_cards", numbers(tables.recoveryCards));
  return ai;
}

core::Result<void> addDocuments(Extraction& extraction, std::span<const Document> documents) {
  for (const Document& document : documents) {
    auto output = yamlOutput(assets::AssetId::parse(document.id), document.node);
    if (!output) {
      return std::unexpected{output.error()};
    }
    extraction.outputs.push_back(std::move(*output));
  }
  return {};
}

core::Result<void> addTexts(Extraction& extraction, std::string_view source,
                            const TextTable& table) {
  auto output = yamlOutput(names::textTable(Language, source), table.node());
  if (!output) {
    return std::unexpected{output.error()};
  }
  extraction.outputs.push_back(std::move(*output));
  return {};
}

} // namespace dwe::dwx::duel_yaml
