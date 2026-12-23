#include <CoreLog.hpp>
#include <PlayerCards.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <string>
#include <utility>

#include "cards_messages.hpp"

namespace dwe::session {

namespace {

using core::YamlNode;
using game::inventory::CardState;

template <typename Numbers>
YamlNode sequenceOf(const Numbers& numbers) {
  YamlNode sequence = YamlNode::sequence();
  for (const std::int32_t number : numbers) {
    sequence.append(YamlNode::scalar(std::to_string(number)));
  }
  return sequence;
}

} // namespace

core::Result<YamlNode> PlayerCards::write() const {
  const CardState state = collection_ ? collection_->state() : CardState{};
  YamlNode root = YamlNode::mapping();
  root.set(std::string{cards_messages::CopiesKey}, sequenceOf(state.copies));
  // The copies say it all until a last copy is given away.
  if (std::ranges::any_of(state.obtained,
                          [this](std::int32_t card) { return collection_->copies(card) == 0; })) {
    root.set(std::string{cards_messages::ObtainedKey}, sequenceOf(state.obtained));
  }
  return root;
}

core::Result<void> PlayerCards::read(const YamlNode& state) {
  assets::YamlReader reader;
  if (!reader.expectKeys(state, cards_messages::SaveText, {cards_messages::CopiesKey},
                         {cards_messages::ObtainedKey})) {
    return std::unexpected{reader.error(cards_messages::SaveName)};
  }
  CardState cards;
  for (const YamlNode& count :
       reader.sequence(reader.field(state, cards_messages::CopiesKey), cards_messages::CopiesKey)) {
    cards.copies.push_back(reader.integer<std::int32_t>(count));
  }
  if (const YamlNode* obtained = state.find(cards_messages::ObtainedKey)) {
    for (const YamlNode& card : reader.sequence(*obtained, cards_messages::ObtainedKey)) {
      cards.obtained.insert(reader.integer<std::int32_t>(card));
    }
  }
  auto read = reader.finish(std::move(cards), cards_messages::SaveName);
  if (!read) {
    return std::unexpected{read.error()};
  }
  if (collection_) {
    collection_->restore(std::move(*read));
  }
  return {};
}

core::Result<void> PlayerCards::readMissing() {
  core::logWarning("{}", cards_messages::MissingInSave);
  if (collection_) {
    collection_->restore({});
  }
  return {};
}

void PlayerCards::setRules(game::inventory::CardRules rules, const assets::CardTable& table) {
  if (collection_) {
    collection_->setRules(std::move(rules));
  } else {
    collection_.emplace(std::move(rules), table);
  }
}

void PlayerCards::clear() {
  if (collection_) {
    collection_->restore({});
  }
}

} // namespace dwe::session
