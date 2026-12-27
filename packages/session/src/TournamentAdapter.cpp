#include <CardsAdapter.hpp>
#include <CollectionRecord.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <MedalsAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryMedals.hpp>
#include <TournamentAdapter.hpp>
#include <TournamentLookups.hpp>

#include <algorithm>
#include <optional>
#include <string>

namespace dwe::session {

core::Result<void> TournamentAdapter::readRules(const ruleset::Ruleset& rules) {
  run_.reset();
  return tables_.read(rules);
}

void TournamentAdapter::tick(GameSession& session, const ruleset::ClockAdvance& /*advance*/) {
  if (run_.running()) {
    return;
  }
  registration_.remind(session);
}

std::string TournamentAdapter::speciesId(std::int32_t number) const {
  const assets::DigimonRow* row = tournamentRowOfNumber(desc_.battle, number);
  return row != nullptr ? row->id : std::string{};
}

bool TournamentAdapter::cupWon(std::int32_t cup) const {
  const auto& cups = tables_.cups();
  const auto found = std::ranges::find(cups, cup, &game::collections::CupDefinition::index);
  if (found != cups.end()) {
    return outlook_.won(*found);
  }
  const game::tournament::TournamentRules* rules = tables_.rules();
  return rules != nullptr && desc_.story != nullptr &&
         desc_.story->state().trigger(rules->wonTriggerBase + cup).value_or(false);
}

bool TournamentAdapter::cupWon(std::string_view cup) const {
  const auto& cups = tables_.cups();
  const auto found = std::ranges::find(cups, cup, &game::collections::CupDefinition::id);
  return found != cups.end() && outlook_.won(*found);
}

core::Result<std::optional<std::string>> TournamentAdapter::awardMedal(GameSession& session) {
  const std::optional<MedalsRules>* medalRules = medals_ != nullptr ? &medals_->rules() : nullptr;
  const game::tournament::TournamentMedalRules* cupsMedal = tables_.medalRules();
  const game::tournament::TournamentTable* table = tables_.table();
  if (cupsMedal == nullptr || table == nullptr || desc_.story == nullptr || medalRules == nullptr ||
      !medalRules->has_value()) {
    return core::fail("there are no tournament medal rules");
  }
  game::story::StoryState& story = desc_.story->state();
  const game::story::MedalRules& rules = (*medalRules)->medals;
  const game::tournament::TournamentMedalFacts facts{
      .trigger =
          [&story](std::int32_t trigger) {
            const auto set = story.trigger(trigger);
            return set && *set;
          },
      .cupsWon = session.progress().tamer().record.tournamentsWon,
      .cardCopies =
          [this](std::int32_t card) {
            return desc_.cards != nullptr ? desc_.cards->copies(card) : 0;
          },
      .hasMedal =
          [&story, &rules](std::int32_t medal) {
            const auto held = game::story::hasMedal(story, rules, medal);
            return held && *held;
          }};
  const std::optional<std::int32_t> result =
      game::tournament::tournamentMedal(*cupsMedal, table->medalIds, facts);
  if (!result) {
    return std::optional<std::string>{};
  }
  const std::int32_t medal = table->medalIds.at(static_cast<std::size_t>(*result));
  if (auto unlocked = game::story::unlockMedal(story, rules, medal); !unlocked) {
    return std::unexpected{unlocked.error()};
  }
  core::logInfo("[port:tournament] scriptCheckTournamentMedal (tournament.c:254): result {}, "
                "medal {}",
                *result, medal);
  return std::optional<std::string>{lines_.sectionLineKey(cupsMedal->linesSection, *result)};
}

} // namespace dwe::session
