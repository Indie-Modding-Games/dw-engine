#include <BattleMoveBook.hpp>
#include <BattleTables.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <Partner.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include "story_game_messages.hpp"

namespace dwe::session {

namespace msg = story_game_messages;

namespace {

// The catalog's move with the original's number.
core::Result<game::battle::MoveRef> moveOfNumber(const game::battle::MoveCatalog* moves,
                                                 std::int64_t number) {
  if (moves == nullptr) {
    return core::fail(std::string{msg::NoMoves});
  }
  for (game::battle::MoveRef move = 0; move < moves->size(); ++move) {
    if (moves->at(move).index == number) {
      return move;
    }
  }
  return core::fail(msg::formatMessage(msg::NoSuchMove, number));
}

} // namespace

core::Result<void> BattleMoveBook::learnMoveNumber(std::int64_t number) {
  const game::battle::MoveCatalog* moves = catalog();
  const auto move = moveOfNumber(moves, number);
  if (!move) {
    return std::unexpected{move.error()};
  }
  learn(moves_, moves->at(*move).id);
  for (const game::battle::MoveRef together : moves->learnedWith(*move)) {
    core::logDebug("[port:story] learnMove (utils2.c:322): {} comes with {}", moves->at(*move).id,
                   moves->at(together).id);
    learn(moves_, moves->at(together).id);
  }
  return {};
}

core::Result<bool> BattleMoveBook::knowsMoveNumber(std::int64_t number) const {
  const game::battle::MoveCatalog* moves = catalog();
  const auto move = moveOfNumber(moves, number);
  if (!move) {
    return std::unexpected{move.error()};
  }
  return knows(moves_, moves->at(*move).id);
}

std::vector<std::int32_t> BattleMoveBook::knownMoveNumbers() const {
  std::vector<std::int32_t> known;
  const game::battle::MoveCatalog* moves = catalog();
  if (moves == nullptr) {
    return known;
  }
  for (game::battle::MoveRef move = 0; move < moves->size(); ++move) {
    const game::battle::BattleMove& entry = moves->at(move);
    if (entry.index < ForgettableMoves && knows(moves_, entry.id)) {
      known.push_back(entry.index);
    }
  }
  std::ranges::sort(known);
  const auto repeats = std::ranges::unique(known);
  known.erase(repeats.begin(), repeats.end());
  return known;
}

void BattleMoveBook::emptyPlaceOf(const assets::DigimonRow& row, std::int32_t number) {
  const game::battle::MoveCatalog& moves = *catalog();
  for (std::optional<MoveSlot>& place : moves_.equipped) {
    if (!place || *place < 0 || std::cmp_greater_equal(*place, row.moves.size())) {
      continue;
    }
    const std::optional<std::string>& id = row.moves.at(static_cast<std::size_t>(*place));
    const auto move = id ? moves.find(*id) : std::nullopt;
    if (move && moves.at(*move).index == number) {
      place.reset();
      return;
    }
  }
}

std::vector<std::string> BattleMoveBook::unlearnMoveNumber(const GameSession& session,
                                                           std::int32_t number) {
  std::vector<std::string> forgotten;
  const game::battle::MoveCatalog* moves = catalog();
  if (moves == nullptr) {
    return forgotten;
  }
  // The first place whose move is this one empties (stats.base.moves[i] = 0xFF).
  if (const assets::DigimonRow* row = tables_->species().rowOf(session.partner().state().species)) {
    emptyPlaceOf(*row, number);
  }
  for (game::battle::MoveRef move = 0; move < moves->size(); ++move) {
    const game::battle::BattleMove& entry = moves->at(move);
    if (entry.index == number && forget(moves_, entry.id)) {
      forgotten.push_back(entry.id);
    }
  }
  return forgotten;
}

} // namespace dwe::session
