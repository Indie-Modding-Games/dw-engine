#include <CareRules.hpp>
#include <GameSession.hpp>
#include <PoopCareAdapter.hpp>
#include <SaveSections.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using game::partner::EventKind;

} // namespace

PoopCareAdapter::PoopCareAdapter(PoopCareDesc desc)
    : setup_{.desc = desc, .rules = std::nullopt}, gifts_{setup_}, rewards_{setup_, save_, gifts_},
      cleanup_{setup_, save_, gifts_, rewards_} {}

ruleset::SectionChecks PoopCareAdapter::sectionChecks() const {
  return {{std::string{game::carer::CarerSectionName},
           [](const ruleset::Section& section) -> core::Result<void> {
             auto rules = game::carer::parseCarerRules(section);
             if (!rules) {
               return std::unexpected{rules.error()};
             }
             return {};
           }}};
}

core::Result<void> PoopCareAdapter::readRules(const ruleset::Ruleset& rules) {
  setup_.rules.reset();
  if (const ruleset::Section* section = rules.section(game::carer::CarerSectionName)) {
    auto read = game::carer::parseCarerRules(*section);
    if (!read) {
      return std::unexpected{read.error()};
    }
    setup_.rules = std::move(*read);
  }
  if (const ruleset::Section* care = rules.section(game::partner::CareSection)) {
    if (auto careRules = game::partner::readCareRules(*care)) {
      setup_.happinessMax = careRules->limits.happinessMax;
    }
  }
  return {};
}

core::Result<void> PoopCareAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, save_, game::save::MigrationChain{});
}

core::Result<void> PoopCareAdapter::startNewGame(GameSession& session) {
  save_.record() = game::carer::newRecord(session.rules().seed());
  rewards_.clearNotices();
  return {};
}

void PoopCareAdapter::tick(GameSession& /*session*/, const ruleset::ClockAdvance& /*advance*/) {
  if (!active()) {
    save_.record().wholeDay = false;
  }
}

void PoopCareAdapter::routePartnerEvent(GameSession& session,
                                        const game::partner::PartnerEvent& event) {
  if (!active()) {
    return;
  }
  switch (event.kind) {
  case EventKind::PoopedOnGround:
    if (!save_.record().kitGiven) {
      rewards_.giveKit();
    }
    break;
  case EventKind::NewDay:
    for (std::int32_t day = 0; day < std::max(event.value, 1); ++day) {
      cleanup_.endDay(session);
    }
    break;
  case EventKind::Died:
    rewards_.apply(session,
                   game::carer::endLife(save_.record(), session.partner().state().species));
    break;
  default:
    break;
  }
}

} // namespace dwe::session
