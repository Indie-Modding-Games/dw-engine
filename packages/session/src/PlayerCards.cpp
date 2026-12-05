#include <CoreLog.hpp>
#include <PlayerCards.hpp>
#include <YamlReader.hpp>

#include <string>
#include <utility>

#include "cards_messages.hpp"

namespace dwe::session {

namespace {

using core::YamlNode;
using game::inventory::CardState;

} // namespace

core::Result<YamlNode> PlayerCards::write() const {
  YamlNode copies = YamlNode::sequence();
  if (collection_) {
    for (const std::int32_t count : collection_->state().copies) {
      copies.append(YamlNode::scalar(std::to_string(count)));
    }
  }
  YamlNode root = YamlNode::mapping();
  root.set(std::string{cards_messages::CopiesKey}, std::move(copies));
  return root;
}

core::Result<void> PlayerCards::read(const YamlNode& state) {
  assets::YamlReader reader;
  if (!reader.expectKeys(state, cards_messages::SaveText, {cards_messages::CopiesKey})) {
    return std::unexpected{reader.error(cards_messages::SaveName)};
  }
  CardState cards;
  for (const YamlNode& count :
       reader.sequence(reader.field(state, cards_messages::CopiesKey), cards_messages::CopiesKey)) {
    cards.copies.push_back(reader.integer<std::int32_t>(count));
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
