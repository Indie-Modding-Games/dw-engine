#include "GymRewards.hpp"

#include <NameKeys.hpp>
#include <PartnerState.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {
namespace {

// trn_reward.c: the brains course's words (reward_messages, reward_mastered): each order
// threshold's lines, in the order of the rules' order_thresholds, then "New orders!" and "was
// mastered!".
constexpr std::array<std::array<std::string_view, 2>, 5> OrderTexts{{
    {"trn.reward_messages.0000", ""},
    {"trn.reward_messages.0001", ""},
    {"trn.reward_messages.0002", "trn.reward_messages.0003"},
    {"trn.reward_messages.0004", ""},
    {"trn.reward_messages.0005", ""},
}};
constexpr std::string_view NewOrdersText = "trn.reward_messages.0006";
constexpr std::string_view MasteredText = "trn.reward_mastered.0000";
// TRN_renderNewOrdersBox draws the text area's rows v 120, 132 and 148 from y 24 in a box at y 18:
// its rows are 6, 18 and 34 pixels down the box.
constexpr std::int32_t NoteFirstRow = 6;
constexpr std::int32_t NoteSecondRow = 18;
constexpr std::int32_t NoteThirdRow = 34;
constexpr std::int32_t GymRewardHundred = 100;

// The rules with each of the ruleset's added specialties teaching its techniques.
game::gym::BrainLearning withAddedSpecialties(const game::gym::BrainLearning& learning,
                                              const GymScreenDesc& desc) {
  const game::battle::AffinityRules& affinity = desc.battle->tables().rules().affinity;
  game::gym::BrainLearning rules = learning;
  const std::size_t first = affinity.factors.size() - affinity.added.size();
  const game::battle::MoveCatalog& catalog = desc.battle->tables().catalog();
  for (std::size_t index = 0; index < affinity.added.size(); ++index) {
    std::vector<std::int32_t> moves;
    for (const std::string& id : affinity.added[index].techniques) {
      if (const std::optional<game::battle::MoveRef> ref = catalog.find(id)) {
        moves.push_back(catalog.at(*ref).index);
      }
    }
    game::gym::addSpecialMoves(rules, first + index, std::move(moves));
  }
  return rules;
}

// trn_reward.c: TRN_tryLearnMove.
void learnMove(const GymScreenDesc& desc, session::GymFieldPorts& ports,
               const game::gym::BrainLearning& learning, std::vector<GymNotice>& notices) {
  const std::string& species = desc.session->partner().state().species;
  const assets::DigimonRow* row = desc.species != nullptr ? desc.species->find(species) : nullptr;
  if (row == nullptr) {
    return;
  }
  const game::battle::MoveCatalog& catalog = desc.battle->tables().catalog();
  const auto learnable = [&](std::int32_t number) {
    return session::learnsNew(*row, catalog, desc.battle->moveBook().moves(), number);
  };
  const auto move = game::gym::trainingMove(withAddedSpecialties(learning, desc), row->special,
                                            learnable, ports.randomBelow(GymRewardHundred));
  const auto id = move ? session::moveIdOf(catalog, *move) : std::nullopt;
  if (!id) {
    return;
  }
  const screens::NameKeys names{desc.species, nullptr, &catalog};
  // The move's name on the first row and "was mastered!" on the second
  // (TRN_renderMoveLearnedBox).
  for (const std::string& learned : desc.battle->moveBook().learnMove(*id)) {
    notices.push_back({.text = names.move(learned), .row = NoteFirstRow, .move = true});
    notices.push_back({.text = std::string{MasteredText}, .row = NoteSecondRow, .move = true});
  }
}

} // namespace

// Each order threshold crossed draws its words on the box's first row, over the last one's, and
// 300 adds a second row; "New orders!" follows in the plain color.
void teachBrains(const GymScreenDesc& desc, session::GymFieldPorts& ports,
                 const game::gym::BrainLearning& learning, const game::gym::Award& award,
                 std::vector<GymNotice>& notices) {
  const auto brains = static_cast<std::size_t>(game::partner::Stat::Brain);
  const game::gym::BrainMilestones milestones =
      game::gym::brainMilestones(learning, award.before.at(brains), award.gains.at(brains));
  const auto rows = game::gym::orderRows(learning, milestones, [](std::size_t rank) {
    return rank < OrderTexts.size() && !OrderTexts.at(rank).back().empty();
  });
  if (rows && rows->first < OrderTexts.size()) {
    notices.push_back({.text = std::string{OrderTexts.at(rows->first).front()},
                       .row = NoteFirstRow,
                       .order = true});
    if (rows->second) {
      notices.push_back({.text = std::string{OrderTexts.at(*rows->second).back()},
                         .row = NoteSecondRow,
                         .order = true});
    }
    notices.push_back(
        {.text = std::string{NewOrdersText}, .row = rows->second ? NoteThirdRow : NoteSecondRow});
    return;
  }
  if (milestones.mayLearnMove) {
    learnMove(desc, ports, learning, notices);
  }
}

} // namespace dwe::app
