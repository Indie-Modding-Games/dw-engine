#pragma once

#include <BattleAdapter.hpp>
#include <CoreError.hpp>
#include <InventoryUse.hpp>
#include <PartnerEvents.hpp>
#include <SimHeadlessSession.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "LoopAim.hpp"

namespace dwe::sim::looptest {

template <typename T>
std::string errorOf(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

[[nodiscard]] bool hasEvent(const std::vector<partner::PartnerEvent>& events,
                            partner::EventKind kind);

// What the carer did over the loop.
struct LoopTally {
  std::int32_t meals = 0;
  std::int32_t toilets = 0;
  std::int32_t sleeps = 0;
  std::int32_t trainings = 0;
  std::int32_t scolds = 0;
  std::int32_t cures = 0;
  std::int32_t battles = 0;
  std::int32_t victories = 0;
};

// The care commands of the loop on one headless game: each one checks its effect on the partner
// as it goes and is counted.
class CheckedCare {
public:
  explicit CheckedCare(HeadlessGame& game) : game_(&game), session_(game.session.get()) {}

  void cure(partner::Condition condition, std::string_view medicine);
  void feed();
  void useToilet();
  void sleep();
  void train(const Course& course, partner::Stat stat);
  void scold();
  void fight(const session::BattleRequest& battle);

  [[nodiscard]] const LoopTally& tally() const { return tally_; }

private:
  // Gives one of an item, putting a stack in the bag first if it has none.
  [[nodiscard]] game::inventory::UseOutcome give(std::string_view id);

  HeadlessGame* game_;
  session::GameSession* session_;
  LoopTally tally_;
};

// Plays the loop on one headless game with a scripted carer: what it does each turn, as a player
// would.
class LoopCarer {
public:
  // The medicines that surely cure the sickness and the injury.
  struct Medicines {
    std::string sickness;
    std::string injury;
  };

  LoopCarer(HeadlessGame& game, const AimedForm& aim, Course course, session::BattleRequest battle,
            Medicines medicines);

  // One carer's turn: the clock moves a turn, then the carer does one thing, as a player would.
  void turn(double seconds);

  [[nodiscard]] const LoopTally& tally() const { return care_.tally(); }

private:
  [[nodiscard]] bool wantsTraining() const;
  [[nodiscard]] bool wantsDiscipline() const;
  // Battles fought up to the aimed form's bonus or the loop's few, while the partner is neither
  // worn out nor injured.
  [[nodiscard]] bool wantsBattle() const;

  session::GameSession* session_;
  std::string startSpecies_;
  AimedForm aim_;
  Course course_;
  session::BattleRequest battle_;
  Medicines medicines_;
  CheckedCare care_;
};

} // namespace dwe::sim::looptest
