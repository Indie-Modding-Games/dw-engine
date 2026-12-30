#include <BattleMoveBook.hpp>
#include <BattleTables.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <Partner.hpp>
#include <SessionMessages.hpp>

#include <algorithm>
#include <iterator>
#include <limits>
#include <span>
#include <utility>

namespace dwe::session {

using messages::formatMessage;

namespace {

// The partner's species row; failing when the battles' species table lacks it.
core::Result<const assets::DigimonRow*> partnerRow(const BattleTables& tables,
                                                   const GameSession& session) {
  const std::string& species = session.partner().state().species;
  const assets::DigimonRow* row = tables.species().rowOf(species);
  if (row == nullptr) {
    return core::fail(formatMessage(messages::UnknownPartnerSpecies, species));
  }
  return row;
}

} // namespace

core::Result<core::YamlNode> BattleMoveBook::write() const {
  return toYaml(moves_);
}

core::Result<void> BattleMoveBook::read(const core::YamlNode& state) {
  auto moves = partnerMovesFromYaml(state);
  if (!moves) {
    return std::unexpected{moves.error()};
  }
  moves_ = std::move(*moves);
  return {};
}

const game::battle::MoveCatalog* BattleMoveBook::catalog() const {
  return tables_->ready() ? &tables_->catalog() : nullptr;
}

core::Result<void> BattleMoveBook::startNewGame(const GameSession& session) {
  moves_ = {};
  if (catalog() == nullptr) {
    return core::fail(std::string{messages::BattleNotRead});
  }
  const auto row = partnerRow(*tables_, session);
  if (!row) {
    return std::unexpected{row.error()};
  }
  const MoveSlot first = tables_->moveRules().newGameSlotOf(session.partner().state().species);
  if (const std::optional<std::string>& move = (*row)->moves.at(static_cast<std::size_t>(first))) {
    learn(moves_, *move);
    moves_.equipped.at(0) = first;
  }
  moves_.equipped.at(game::battle::FinisherSlot) = finisherSlot(**row, *catalog());
  return {};
}

void BattleMoveBook::reborn() {
  moves_.equipped = {};
  moves_.equipped.at(0) = tables_->moveRules().rebornSlot;
}

std::vector<std::string> BattleMoveBook::learnMove(std::string_view move) {
  std::vector<std::string> learned;
  if (learn(moves_, move)) {
    learned.emplace_back(move);
  }
  const game::battle::MoveCatalog* moves = catalog();
  if (moves == nullptr) {
    return learned;
  }
  if (const auto ref = moves->find(move)) {
    for (const game::battle::MoveRef paired : moves->learnedWith(*ref)) {
      const std::string& id = moves->at(paired).id;
      if (learn(moves_, id)) {
        learned.push_back(id);
      }
    }
  }
  return learned;
}

std::vector<std::string> BattleMoveBook::learnAllMoves(const GameSession& session) {
  const assets::DigimonRow* row = tables_->species().rowOf(session.partner().state().species);
  if (row == nullptr || catalog() == nullptr) {
    return {};
  }
  std::vector<std::string> learned;
  for (const std::string& move : learnableMoves(*row, *catalog())) {
    std::ranges::move(learnMove(move), std::back_inserter(learned));
  }
  return learned;
}

void BattleMoveBook::evolveMoves(const std::optional<std::string>& learned,
                                 const game::evolution::EquippedMoves& equipped) {
  if (learned) {
    learn(moves_, *learned);
    const game::battle::MoveCatalog* moves = catalog();
    const std::optional<game::battle::MoveRef> move =
        moves != nullptr ? moves->find(*learned) : std::nullopt;
    if (move) {
      for (const game::battle::MoveRef together : moves->learnedWith(*move)) {
        learn(moves_, moves->at(together).id);
      }
    }
  }
  // The result's four places keep the original's order: the fourth is the finisher, which enters
  // the fifth slot.
  for (std::size_t place = 0; place < equipped.size(); ++place) {
    moves_.equipped.at(place == 3 ? game::battle::FinisherSlot : place) = equipped.at(place);
  }
  const auto place = [&](std::size_t index) {
    const std::optional<MoveSlot>& slot = moves_.equipped.at(index);
    return slot ? std::to_string(*slot) : std::string{"-"};
  };
  core::logDebug(
      "[port:evolution] EVL_applyEvolution (evl.c:1449): learns {}, equips {} {} {} {} {}",
      learned.value_or("nothing"), place(0), place(1), place(2), place(3), place(4));
}

core::Result<void> BattleMoveBook::equip(const GameSession& session, std::size_t place,
                                         std::optional<MoveSlot> slot) {
  if (place >= moves_.equipped.size()) {
    return core::fail(formatMessage(messages::MovePlaceOutside, place, moves_.equipped.size()));
  }
  if (slot) {
    const auto row = partnerRow(*tables_, session);
    if (!row) {
      return std::unexpected{row.error()};
    }
    const std::optional<std::string>* move = nullptr;
    if (*slot >= 0 && std::cmp_less(*slot, (*row)->moves.size())) {
      move = &(*row)->moves.at(static_cast<std::size_t>(*slot));
    }
    if (move == nullptr || !move->has_value()) {
      return core::fail(
          formatMessage(messages::NoMoveAtSlot, session.partner().state().species, *slot));
    }
    // The menu offers only the techniques it learned (utils2.c: hasMove); the finisher comes with
    // the species.
    if (place != game::battle::FinisherSlot && !knows(moves_, **move)) {
      return core::fail(formatMessage(messages::MoveNotLearned, **move));
    }
  }
  moves_.equipped.at(place) = slot;
  return {};
}

void BattleMoveBook::teachWithoutTechniques(const GameSession& session) {
  const auto* row = tables_->species().rowOf(session.partner().state().species);
  const game::battle::MoveCatalog* moves = catalog();
  const auto techniques = std::span{moves_.equipped}.first(game::battle::FinisherSlot);
  if (row == nullptr || moves == nullptr ||
      std::ranges::any_of(techniques, [](const auto& slot) { return slot.has_value(); })) {
    return;
  }
  const std::vector<std::string> own = learnableMoves(*row, *moves);
  if (own.empty() ||
      std::ranges::any_of(own, [&](const std::string& move) { return knows(moves_, move); })) {
    return;
  }
  const auto powerOf = [&](const std::string& move) {
    const std::int32_t power = moves->at(*moves->find(move)).power;
    return power > 0 ? power : std::numeric_limits<std::int32_t>::max();
  };
  const std::string& weakest = *std::ranges::min_element(own, {}, powerOf);
  learnMove(weakest);
  techniques.front() = static_cast<MoveSlot>(
      std::ranges::distance(row->moves.begin(), std::ranges::find(row->moves, weakest)));
}

TechniqueToggle BattleMoveBook::toggleTechnique(const GameSession& session, MoveSlot slot) {
  const auto* species = tables_->species().rowOf(session.partner().state().species);
  return species && catalog() ? session::toggleTechnique(moves_, *species, *catalog(), slot)
                              : TechniqueToggle::Unavailable;
}

bool BattleMoveBook::canFinishTechniqueEdit(const GameSession& session) const {
  const auto* species = tables_->species().rowOf(session.partner().state().species);
  return species && catalog() && session::canFinishTechniqueEdit(moves_, *species, *catalog());
}

} // namespace dwe::session
