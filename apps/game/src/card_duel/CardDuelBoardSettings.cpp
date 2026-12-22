#include "CardDuelBoardSettings.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <span>
#include <utility>

namespace dwe::app {
namespace {

namespace duel = game::card_duel;
using screens::ScreenSettings;

constexpr std::array<std::string_view, 3> KindNames{"creature", "option", "evolve"};

std::int32_t pointsOf(const duel::DuelState& board, const duel::PlayerState& player) {
  std::int32_t total = 0;
  for (const duel::CardRef card : player.zones.points.slots()) {
    total += card == duel::NoCard ? 0 : player.card(card).creature.pointValue;
  }
  return std::min(total, board.rules.pointCap);
}

std::int32_t fullHpOf(const duel::PlayerState& player) {
  const duel::CardRef active = player.active();
  const std::int32_t placed =
      active == duel::NoCard
          ? 0
          : duel::placedStat(player.card(active).creature.hp, player.fighter.statPenalty);
  return std::max(placed, player.fighter.hp);
}

// One side of the table, written under card_duel.side.<n>.
class SideWriter {
public:
  SideWriter(ScreenSettings& out, const CardDuelTable& table, const CardDuelLook& look,
             std::uint8_t side)
      : out_{out}, table_{table}, look_{look}, board_{*table.play().board()}, side_{side},
        index_{static_cast<std::uint8_t>(table.play().match()->human() ^ side)},
        player_{board_.player(index_)}, prefix_{std::format("card_duel.side.{}", side)} {}

  void write() {
    writeSeat();
    writeFighter();
    writeRow("points_card", player_.zones.points.slots());
    writeRow("below", below());
    const duel::PlayerZones& zones = player_.zones;
    add("deck", static_cast<double>(zones.deck.count()));
    add("discard", static_cast<double>(zones.discard.count()));
    add("hand", static_cast<double>(zones.hand.count()));
    addCard("active", player_.active());
    addCard("discard_top", zones.discard.top());
    addCard("played", zones.played);
  }

private:
  void add(std::string_view name, double value) {
    addSetting(out_, std::format("{}.{}", prefix_, name), value);
  }

  void addCard(std::string_view name, duel::CardRef ref) {
    addCardSettings(out_, std::format("{}.{}", prefix_, name), *table_.data(), look_,
                    cardIdOf(board_, index_, ref));
  }

  void writeSeat() {
    const auto& deck = table_.play().match()->duel().setup().sides.at(index_).deckId;
    add("deck_id", deck ? *deck : -1);
    addTextSetting(out_, prefix_ + ".back", look_.seats.at(side_).back);
    addTextSetting(out_, prefix_ + ".portrait", look_.seats.at(side_).portrait);
  }

  void writeFighter() {
    const duel::Fighter& fighter = player_.fighter;
    const CardDuelNote* note = table_.play().pages().first();
    add("hp", fighter.hp);
    add("hp_full", fullHpOf(player_));
    add("hp_lost", note == nullptr ? 0 : note->lost.at(side_));
    add("points", pointsOf(board_, player_));
    add("wins", player_.wins);
    // The computer's attack stays hidden until the battle, past both supports.
    const bool fighting =
        note != nullptr && note->first >= 0 && note->kind != CardDuelNoteKind::RivalSupport;
    const bool hidden = side_ == 1 && !fighting;
    add("choice", hidden || fighter.attackChoice >= duel::AttackCount ? -1 : fighter.attackChoice);
    for (std::size_t slot = 0; slot < duel::AttackCount; ++slot) {
      const std::int32_t shown = fighter.shownAttacks.at(slot);
      const std::int32_t base = fighter.baseAttacks.at(slot);
      add(std::format("attack.{}", slot), shown);
      add(std::format("attack.{}.change", slot), shown > base ? 1 : (shown < base ? -1 : 0));
    }
    const std::int8_t first =
        note != nullptr && note->first >= 0
            ? note->first
            : static_cast<std::int8_t>(board_.turnPlayer == index_ ? side_ : side_ ^ 1U);
    add("first", first == static_cast<std::int8_t>(side_) ? 1 : 0);
  }

  // The creatures under the one on the field, the nearest first.
  [[nodiscard]] std::span<const duel::CardRef> below() const {
    const auto stack = player_.zones.stack.slots();
    const auto top = std::ranges::find(stack, player_.active());
    return top == stack.end() ? stack.last(0)
                              : stack.subspan(static_cast<std::size_t>(top - stack.begin()) + 1);
  }

  void writeRow(std::string_view name, std::span<const duel::CardRef> cards) {
    std::size_t count = 0;
    for (const duel::CardRef card : cards) {
      if (card != duel::NoCard) {
        addCard(std::format("{}.{}", name, count), card);
        ++count;
      }
    }
    add(std::format("{}.count", name), static_cast<double>(count));
  }

  ScreenSettings& out_;
  const CardDuelTable& table_;
  const CardDuelLook& look_;
  const duel::DuelState& board_;
  std::uint8_t side_;
  std::uint8_t index_;
  const duel::PlayerState& player_;
  std::string prefix_;
};

} // namespace

void addSetting(ScreenSettings& out, std::string name, double value) {
  out.push_back({.name = std::move(name), .value = value});
}

void addTextSetting(ScreenSettings& out, std::string name, std::string_view value) {
  out.push_back({.name = std::move(name), .value = std::string{value}});
}

void addCardSettings(ScreenSettings& out, const std::string& prefix, const duel::CardDuelData& data,
                     const CardDuelLook& look, std::int32_t id) {
  const duel::CardDef* card = id < 0 ? nullptr : data.card(static_cast<duel::CardId>(id));
  addSetting(out, prefix + ".card", card == nullptr ? -1 : id);
  if (card == nullptr) {
    return;
  }
  const duel::CreatureStats& stats = card->creature;
  addTextSetting(out, prefix + ".kind", KindNames.at(static_cast<std::size_t>(card->kind)));
  addTextSetting(out, prefix + ".picture", look.pictureOf(card->id));
  addSetting(out, prefix + ".level", static_cast<double>(stats.level));
  addSetting(out, prefix + ".specialty", stats.specialty);
  addSetting(out, prefix + ".hp", stats.hp);
  addSetting(out, prefix + ".points", stats.pointValue);
  addSetting(out, prefix + ".cost", stats.evolveCost);
  for (std::size_t slot = 0; slot < duel::AttackCount; ++slot) {
    addSetting(out, std::format("{}.attack.{}", prefix, slot), stats.attacks.at(slot));
  }
  addSetting(out, prefix + ".cross", stats.crossEffect);
  addSetting(out, prefix + ".effect", static_cast<double>(card->evolve));
}

void addBoardSettings(ScreenSettings& out, const CardDuelTable& table, const CardDuelLook& look) {
  for (std::uint8_t side = 0; side < 2; ++side) {
    SideWriter{out, table, look, side}.write();
  }
}

} // namespace dwe::app
