#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <PoopPileStore.hpp>
#include <YamlReader.hpp>

#include <string>
#include <utility>

#include "poop_messages.hpp"

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using game::partner::PoopPile;
using game::partner::PoopPiles;
using game::partner::Tile;

constexpr std::string_view CursorKey = "cursor";
constexpr std::string_view PilesKey = "piles";
constexpr std::string_view SlotKey = "slot";
constexpr std::string_view MapKey = "map";
constexpr std::string_view XKey = "x";
constexpr std::string_view YKey = "y";
constexpr std::string_view SizeKey = "size";

YamlNode integerNode(std::int64_t value) {
  return YamlNode::scalar(std::to_string(value));
}

YamlNode pileNode(std::size_t slot, const PoopPile& pile) {
  YamlNode entry = YamlNode::mapping();
  entry.set(std::string{SlotKey}, integerNode(static_cast<std::int64_t>(slot)));
  entry.set(std::string{MapKey}, YamlNode::scalar(pile.map));
  entry.set(std::string{XKey}, integerNode(pile.tile.x));
  entry.set(std::string{YKey}, integerNode(pile.tile.y));
  entry.set(std::string{SizeKey}, integerNode(pile.size));
  return entry;
}

} // namespace

core::Result<YamlNode> PoopPileStore::write() const {
  YamlNode piles = YamlNode::sequence();
  std::size_t cursor = 0;
  if (piles_) {
    const auto slots = piles_->slots();
    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
      if (slots[slot].size != 0) {
        piles.append(pileNode(slot, slots[slot]));
      }
    }
    cursor = piles_->cursor();
  }
  YamlNode root = YamlNode::mapping();
  root.set(std::string{CursorKey}, integerNode(static_cast<std::int64_t>(cursor)));
  root.set(std::string{PilesKey}, std::move(piles));
  return root;
}

core::Result<void> PoopPileStore::read(const YamlNode& state) {
  YamlReader reader;
  if (!reader.expectKeys(state, poop_messages::SaveText, {CursorKey, PilesKey})) {
    return std::unexpected{reader.error(poop_messages::SaveName)};
  }
  const auto cursor = reader.integer<std::uint32_t>(reader.field(state, CursorKey));
  std::vector<PoopPile> slots;
  for (const YamlNode& entry : reader.sequence(reader.field(state, PilesKey), PilesKey)) {
    if (!reader.expectKeys(entry, poop_messages::PileText,
                           {SlotKey, MapKey, XKey, YKey, SizeKey})) {
      break;
    }
    const auto slot = reader.integer<std::uint16_t>(reader.field(entry, SlotKey));
    PoopPile pile{.map = reader.text(reader.field(entry, MapKey)),
                  .tile = {.x = reader.integer<std::int32_t>(reader.field(entry, XKey)),
                           .y = reader.integer<std::int32_t>(reader.field(entry, YKey))},
                  .size = reader.integer<std::int32_t>(reader.field(entry, SizeKey))};
    if (slot >= slots.size()) {
      slots.resize(static_cast<std::size_t>(slot) + 1);
    }
    slots[slot] = std::move(pile);
  }
  auto read = reader.finish(std::move(slots), poop_messages::SaveName);
  if (!read) {
    return std::unexpected{read.error()};
  }
  pending_.clear();
  if (piles_) {
    piles_->restore(std::move(*read), cursor);
  }
  return {};
}

core::Result<void> PoopPileStore::readMissing() {
  core::logWarning("{}", poop_messages::MissingInSave);
  clear();
  return {};
}

void PoopPileStore::limit(const game::partner::ToiletRules& toilet) {
  PoopPiles piles{toilet};
  if (piles_) {
    const auto slots = piles_->slots();
    piles.restore({slots.begin(), slots.end()}, piles_->cursor());
  }
  piles_ = std::move(piles);
}

void PoopPileStore::clear() {
  pending_.clear();
  if (piles_) {
    piles_->restore({}, 0);
  }
}

std::optional<PendingPile> PoopPileStore::nextPending() const {
  if (pending_.empty()) {
    return std::nullopt;
  }
  return pending_.front();
}

std::optional<Tile> PoopPileStore::placePending(GameSession& session, std::string_view map,
                                                Tile tile, std::int32_t rotation) {
  if (pending_.empty()) {
    return std::nullopt;
  }
  const PendingPile pile = pending_.front();
  pending_.pop_front();
  if (!piles_) {
    return std::nullopt;
  }
  const Tile placed = piles_->place(map, tile, rotation, pile.size, session.random());
  core::logDebug("[port:poop] createPoopPile (partner_impl.c): {} size {} at ({}, {}) from ({}, "
                 "{}) facing {}",
                 map, pile.size, placed.x, placed.y, tile.x, tile.y, rotation);
  return placed;
}

std::vector<PoopPile> PoopPileStore::onMap(std::string_view map) const {
  return piles_ ? piles_->onMap(map) : std::vector<PoopPile>{};
}

std::optional<std::int32_t> PoopPileStore::remove(std::string_view map, Tile tile) {
  return piles_ ? piles_->remove(map, tile) : std::nullopt;
}

} // namespace dwe::session
