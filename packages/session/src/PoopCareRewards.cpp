#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <GameSession.hpp>
#include <PoopCareGifts.hpp>
#include <PoopCareRewards.hpp>
#include <PoopCareSave.hpp>

#include <algorithm>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

constexpr std::string_view KitGiven = "poop care: Jijimon hands over the bag and scoop ({}, {})";

} // namespace

void PoopCareRewards::apply(GameSession& session, const game::carer::Outcome& outcome) {
  if (outcome.points != 0) {
    notices_.push_back({.kind = CareNotice::Kind::Points, .points = outcome.points});
  }
  for (const std::string& id : outcome.achievements) {
    notices_.push_back({.kind = CareNotice::Kind::Achievement, .id = id});
  }
  for (const std::string& id : outcome.partnerAchievements) {
    notices_.push_back({.kind = CareNotice::Kind::PartnerAchievement, .id = id});
  }
  claim(session);
  if (!outcome.streak) {
    return;
  }
  game::carer::GiftPool pool = gifts_->giftPool();
  if (auto prize = game::carer::claimStreak(save_->record(), *setup_->rules, outcome, pool)) {
    cheer(session, prize->happiness);
    notices_.push_back(gifts_->give({.kind = CareNotice::Kind::Streak,
                                     .points = *outcome.streak,
                                     .id = std::to_string(*outcome.streak),
                                     .given = std::move(prize->given)}));
  }
}

void PoopCareRewards::claim(GameSession& session) {
  game::carer::GiftPool pool = gifts_->giftPool();
  for (game::carer::LevelPrize& prize :
       game::carer::claimLevels(save_->record(), *setup_->rules, pool)) {
    cheer(session, prize.happiness);
    notices_.push_back(gifts_->give({.kind = CareNotice::Kind::Level,
                                     .id = setup_->rules->levels[prize.level].id,
                                     .given = std::move(prize.given)}));
  }
}

void PoopCareRewards::cheer(GameSession& session, std::int32_t happiness) const {
  if (happiness <= 0) {
    return;
  }
  game::partner::PartnerState state = session.partner().state();
  state.mood.happiness = std::min(state.mood.happiness + happiness, setup_->happinessMax);
  session.partner().growth().takeStoryChange(std::move(state));
}

void PoopCareRewards::giveKit() {
  const game::carer::CarerRules& rules = *setup_->rules;
  save_->record().kitGiven = true;
  bool kept = false;
  if (gifts_->hasKit() || !gifts_->giveItem(rules.kitItem, 1, kept)) {
    return;
  }
  core::logInfo("{}", core::formatMessage(KitGiven, rules.kitItem, kept));
  notices_.push_back({.kind = CareNotice::Kind::Kit, .id = rules.kitItem, .kept = kept});
}

void PoopCareRewards::praise(std::int32_t species, const game::carer::Praise& spoken) {
  const game::carer::CarerRules& rules = *setup_->rules;
  game::carer::CarerRecord& record = save_->record();
  CareNotice notice{.kind = CareNotice::Kind::Praise,
                    .id = rules.levels[game::carer::levelOf(rules, record.score)].id,
                    .speaker = species,
                    .variant = spoken.variant};
  if (spoken.gift) {
    game::carer::GiftPool pool = gifts_->giftPool();
    if (auto gift =
            game::carer::drawGift(record, rules, pool, game::carer::GiftKind::MissingCard)) {
      notice.given.push_back(std::move(*gift));
    }
  }
  notices_.push_back(gifts_->give(std::move(notice)));
}

} // namespace dwe::session
