#include <CoopDuel.hpp>
#include <CoopProtocol.hpp>

#include <doctest/doctest.h>

#include <vector>

#include "coop/duels/CoopDuelView.hpp"

namespace coop = dwe::game::coop;
using dwe::app::DuelCandidate;
using dwe::app::DuelMoment;

TEST_CASE("a player's own game judges what keeps it from a duel, battle first") {
  CHECK(dwe::app::duelBlockOf({}) == coop::DuelBlock::None);
  CHECK(dwe::app::duelBlockOf({.busy = true}) == coop::DuelBlock::Busy);
  CHECK(dwe::app::duelBlockOf({.partnerReborn = true, .busy = true}) == coop::DuelBlock::Reborn);
  CHECK(dwe::app::duelBlockOf({.asleep = true, .partnerReborn = true}) == coop::DuelBlock::Asleep);
  CHECK(dwe::app::duelBlockOf({.battling = true, .asleep = true}) == coop::DuelBlock::Battling);
  CHECK(dwe::app::duelOutcomeOf(coop::DuelBlock::Battling) == coop::DuelOutcome::Battling);
  CHECK(dwe::app::duelOutcomeOf(coop::DuelBlock::Asleep) == coop::DuelOutcome::Asleep);
  CHECK(dwe::app::duelOutcomeOf(coop::DuelBlock::Reborn) == coop::DuelOutcome::Reborn);
  CHECK(dwe::app::duelOutcomeOf(coop::DuelBlock::Busy) == coop::DuelOutcome::Busy);
  // A species that another game lacks is no matter of waiting: it is told before the rest.
  CHECK(dwe::app::duelBlockOf({.apart = true, .battling = true}) == coop::DuelBlock::Species);
  CHECK(dwe::app::duelOutcomeOf(coop::DuelBlock::Species) == coop::DuelOutcome::Species);
}

TEST_CASE("a closed duel's notice names the outcome, about this player or the other") {
  using dwe::app::duelNoticeKey;
  CHECK(duelNoticeKey(coop::DuelOutcome::Won, false, false) == "coop_duel.notice.won");
  CHECK(duelNoticeKey(coop::DuelOutcome::Won, true, false) == "coop_duel.notice.won_self");
  CHECK(duelNoticeKey(coop::DuelOutcome::Draw, true, false) == "coop_duel.notice.draw");
  CHECK(duelNoticeKey(coop::DuelOutcome::Refused, false, false) == "coop_duel.notice.refused");
  CHECK(duelNoticeKey(coop::DuelOutcome::Expired, true, false) == "coop_duel.notice.expired_self");
  CHECK(duelNoticeKey(coop::DuelOutcome::Left, false, false) == "coop_duel.notice.left");
  CHECK(duelNoticeKey(coop::DuelOutcome::Left, false, true) == "coop_duel.notice.left_watching");
  CHECK(duelNoticeKey(coop::DuelOutcome::Failed, true, false) == "coop_duel.notice.failed");
  CHECK(duelNoticeKey(coop::DuelOutcome::Asleep, false, false) == "coop_duel.notice.asleep");
  CHECK(duelNoticeKey(coop::DuelOutcome::Reborn, true, false) == "coop_duel.notice.reborn_self");
  CHECK(duelNoticeKey(coop::DuelOutcome::Species, false, false) == "coop_duel.notice.species");
  CHECK(duelNoticeKey(coop::DuelOutcome::Species, true, false) == "coop_duel.notice.species_self");
}

TEST_CASE("a challenge counts its fifteen seconds down to zero") {
  CHECK(dwe::app::duelSecondsLeft(0) == coop::DuelAskSeconds);
  CHECK(dwe::app::duelSecondsLeft(59) == coop::DuelAskSeconds);
  CHECK(dwe::app::duelSecondsLeft(60) == coop::DuelAskSeconds - 1);
  CHECK(dwe::app::duelSecondsLeft(coop::DuelAskSeconds * 60) == 0);
  CHECK(dwe::app::duelSecondsLeft(100000) == 0);
}

TEST_CASE("the action key challenges the nearest player whose body or partner is in reach") {
  const glm::vec3 self{0.0F, 0.0F, 0.0F};
  const std::vector<DuelCandidate> others{
      {.player = 1, .body = glm::vec3{250.0F, 0.0F, 0.0F}, .partner = std::nullopt},
      {.player = 2,
       .body = glm::vec3{900.0F, 0.0F, 0.0F},
       .partner = glm::vec3{0.0F, 9.0F, 120.0F}},
      {.player = 3, .body = std::nullopt, .partner = std::nullopt},
  };
  CHECK(dwe::app::nearestDuelist(self, others) == coop::PlayerId{2});
  const std::vector<DuelCandidate> far{
      {.player = 1,
       .body = glm::vec3{dwe::app::DuelReach + 1.0F, 0.0F, 0.0F},
       .partner = std::nullopt},
  };
  CHECK_FALSE(dwe::app::nearestDuelist(self, far).has_value());
  CHECK_FALSE(dwe::app::nearestDuelist(self, {}).has_value());
}
