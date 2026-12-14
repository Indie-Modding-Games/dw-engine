#include "CounterCupList.hpp"

#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <span>
#include <string>
#include <vector>

#include "CollectionViews.hpp"
#include "CupListPublisher.hpp"
#include "MedalGridSettings.hpp"
#include "curling/cup/CurlingCupRunner.hpp"

namespace dwe::app {

bool addsPackCups(const session::TournamentAdapter* tournament) {
  return tournament != nullptr &&
         std::ranges::any_of(tournament->tables().cups(), &game::collections::CupDefinition::added);
}

bool CounterCupList::offered() const {
  return addsPackCups(desc_.tournament);
}

void CounterCupList::open() {
  desc_.ui->setSetting(collection_settings::Notice, std::string{});
  desc_.ui->show(CollectionsDocument, true,
                 ui::UiArguments{{"page", std::string{"cups"}}, {"counter", true}});
}

bool CounterCupList::shown() const {
  return desc_.ui->isVisible(CollectionsDocument);
}

game::collections::CupRefusal CounterCupList::pick(std::string_view cup) {
  using game::collections::CupRefusal;
  const auto& tables = desc_.tournament->tables();
  const auto cups = tables.cups();
  const auto found = std::ranges::find(cups, cup, &game::collections::CupDefinition::id);
  if (found == cups.end()) {
    return CupRefusal::BaseCup;
  }
  const auto* schedule = tables.scheduleRules();
  const auto* table = tables.table();
  const std::int32_t cycle = schedule != nullptr ? schedule->cycleDays : 1;
  const std::int32_t today = desc_.session->clock().time().day;
  const CupRefusal refusal = game::collections::entryRefusal(
      *found, {.cycleDay = cycle > 0 ? today % cycle : 0,
               .schedule = table != nullptr ? std::span{table->days}
                                            : std::span<const std::vector<std::int32_t>>{},
               .partner = cupPartnerEntrant(desc_.session, desc_.species),
               .rink = curlingCups_ != nullptr && curlingCups_->playable()});
  if (refusal != CupRefusal::None) {
    core::logInfo("[collections] the counter turns down cup {}: {}", cup,
                  game::collections::refusalKey(refusal));
    desc_.ui->setSetting(collection_settings::Notice,
                         std::string{game::collections::refusalKey(refusal)});
    desc_.ui->setSetting(collection_settings::NoticeCount, static_cast<double>(++notices_));
    return refusal;
  }
  desc_.ui->hide(CollectionsDocument);
  if (found->game == game::collections::CupGame::Curling) {
    curlingCups_->queue(found->id);
  }
  return CupRefusal::None;
}

bool CounterCupList::curling(std::string_view cup) const {
  const auto cups = desc_.tournament->tables().cups();
  const auto found = std::ranges::find(cups, cup, &game::collections::CupDefinition::id);
  return found != cups.end() && found->game == game::collections::CupGame::Curling;
}

} // namespace dwe::app
