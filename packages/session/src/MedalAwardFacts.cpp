#include <BattleAdapter.hpp>
#include <CardMarket.hpp>
#include <CardMarketAlbum.hpp>
#include <CardsAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <MedalAwardFacts.hpp>
#include <PartnerState.hpp>
#include <PoopCareAdapter.hpp>
#include <StoryAdapter.hpp>
#include <TournamentAdapter.hpp>

#include <utility>

namespace dwe::session {

namespace {

using game::collections::AwardKind;
using game::collections::AwardStat;
using game::partner::Stat;

constexpr std::array<Stat, game::collections::AwardStatCount> StatOrder{
    Stat::Hp, Stat::Mp, Stat::Offense, Stat::Defense, Stat::Speed, Stat::Brain};

} // namespace

MedalAwardFacts::MedalAwardFacts(const GameSession& session, const MedalAwardSources& sources,
                                 const game::story::MedalRules& rules,
                                 std::function<std::int64_t()> medalsHeld, std::string difficulty)
    : session_{&session}, sources_{sources}, rules_{&rules}, medalsHeld_{std::move(medalsHeld)},
      difficulty_{std::move(difficulty)} {}

bool MedalAwardFacts::holds(AwardKind kind, std::int32_t number) const {
  switch (kind) {
  case AwardKind::MovesLearned:
    return sources_.battle != nullptr &&
           sources_.battle->moveBook().knowsMoveNumber(number).value_or(false);
  case AwardKind::SpeciesRaised:
    return sources_.story != nullptr && sources_.story->record().raised(number);
  case AwardKind::CardsHeld:
    return sources_.cards != nullptr && sources_.cards->copies(number) > 0;
  default:
    return false;
  }
}

std::int32_t MedalAwardFacts::rangeEnd(AwardKind kind) const {
  switch (kind) {
  case AwardKind::MovesLearned:
    return rules_->allMoves ? rules_->allMoves->count : 0;
  case AwardKind::SpeciesRaised:
    return rules_->allRaised ? rules_->allRaised->end : 0;
  case AwardKind::CardsHeld:
    return rules_->allCards ? rules_->allCards->count : 0;
  default:
    return 0;
  }
}

std::int64_t MedalAwardFacts::number(AwardKind kind) const {
  switch (kind) {
  case AwardKind::Money:
    return sources_.inventory != nullptr ? sources_.inventory->inventory().money() : 0;
  case AwardKind::Year:
    return session_->clock().time().year;
  case AwardKind::FishCaught:
    return session_->partner().state().evolution.fishCaught;
  case AwardKind::CupsWonCount:
    return session_->progress().tamer().record.tournamentsWon;
  case AwardKind::TamerLevel:
    return session_->progress().tamer().level;
  case AwardKind::MedalsHeld:
    return medalsHeld_ ? medalsHeld_() : 0;
  case AwardKind::CarerLevel:
    return carerLevel();
  case AwardKind::DuelCards:
    return sources_.cardMarket != nullptr && sources_.cardMarket->active()
               ? game::card_market::albumProgress(sources_.cardMarket->rules(),
                                                  sources_.cardMarket->collection().owned())
                     .owned
               : 0;
  default:
    return 0;
  }
}

std::int64_t MedalAwardFacts::stat(AwardStat stat) const {
  return session_->partner().state().stats.base[StatOrder.at(static_cast<std::size_t>(stat))];
}

std::int64_t MedalAwardFacts::variable(std::int32_t variable) const {
  return sources_.story != nullptr ? sources_.story->state().variable(variable).value_or(0) : 0;
}

bool MedalAwardFacts::trigger(std::int32_t trigger) const {
  return sources_.story != nullptr && sources_.story->state().trigger(trigger).value_or(false);
}

bool MedalAwardFacts::cupWon(std::string_view cup) const {
  return sources_.tournament != nullptr && sources_.tournament->cupWon(cup);
}

std::int64_t MedalAwardFacts::carerLevel() const {
  const PoopCareAdapter* carer = sources_.carer;
  if (carer == nullptr || !carer->active() || carer->rules() == nullptr) {
    return 0;
  }
  return static_cast<std::int64_t>(game::carer::levelOf(*carer->rules(), carer->record().score)) +
         1;
}

bool MedalAwardFacts::gameCleared() const {
  return session_->progress().gameCleared();
}

} // namespace dwe::session
