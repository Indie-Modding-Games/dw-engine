#include "calendar/CalendarPage.hpp"

#include <GameSession.hpp>
#include <NameKeys.hpp>
#include <PartnerState.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

namespace dwe::app {
namespace {

using session::CupState;
using session::OutlookCup;

constexpr std::string_view CalendarRevisionSetting = "calendar.revision";
constexpr std::string_view ArenaOpenSetting = "calendar.arena_open";
constexpr std::string_view PartnerSetting = "calendar.partner";
constexpr std::string_view DaysSetting = "calendar.days";
constexpr std::string_view CupsSetting = "calendar.cups";
constexpr std::string_view SignedSetting = "calendar.signed";
constexpr std::string_view SignedDaySetting = "calendar.signed_day";
constexpr std::string_view SignUpUntilSetting = "calendar.sign_up_until";
constexpr std::string_view EnterUntilSetting = "calendar.enter_until";

std::string_view stateName(CupState state) {
  switch (state) {
  case CupState::Unknown:
    return "unknown";
  case CupState::Closed:
    return "closed";
  case CupState::Open:
    return "open";
  case CupState::Won:
    return "won";
  }
  return "unknown";
}

std::string nameKey(const OutlookCup& cup) {
  return cup.added || cup.index < 0
             ? cup.name
             : screens::mainLabelKey("tournament_names", static_cast<std::size_t>(cup.index));
}

void publishCup(ui::Ui& ui, std::size_t at, const OutlookCup& cup) {
  const auto put = [&](std::string_view field, ui::UiValue value) {
    ui.setSetting(std::format("calendar.cup.{}.{}", at, field), std::move(value));
  };
  const auto count = [&](std::string_view field, std::int32_t number) {
    put(field, static_cast<double>(number));
  };
  put("state", std::string{stateName(cup.state)});
  put("name", nameKey(cup));
  count("index", cup.added ? -1 : cup.index);
  put("grade", cup.grade);
  put("banner", cup.banner.empty() ? std::string{} : "/" + cup.banner);
  put("admits", cup.admitsPartner);
  count("rivals", cup.progress.rivals);
  count("rivals_needed", cup.progress.rivalsNeeded);
  count("recruits", cup.progress.recruits);
  count("recruits_needed", cup.progress.recruitsNeeded);
  put("grade_a_needed", cup.progress.gradeANeeded);
  put("grade_a_won", cup.progress.gradeAWon);
}

} // namespace

void CalendarPage::update() {
  if (desc_.session == nullptr || !desc_.session->playing() ||
      !desc_.ui->isVisible(CalendarDocument)) {
    shown_.reset();
    return;
  }
  Moment now = moment();
  if (shown_ != now) {
    publish(now);
    shown_ = std::move(now);
  }
}

CalendarPage::Moment CalendarPage::moment() const {
  const auto& clock = desc_.session->clock();
  Moment now{.year = clock.time().year,
             .day = clock.time().day,
             .species = desc_.session->partner().state().species,
             .entry = std::nullopt};
  if (desc_.tournament != nullptr) {
    // An entry is for today or tomorrow. A missed one stays until the notice at noon, but is no
    // longer one the player holds.
    const std::int32_t year = clock.rules().daysPerYear;
    const auto entry = desc_.tournament->registration().entry(year);
    if (entry && (entry->day - now.day + year) % year <= 1) {
      now.entry = entry;
    }
  }
  return now;
}

void CalendarPage::publish(const Moment& now) {
  ui::Ui& ui = *desc_.ui;
  std::vector<OutlookCup> cups;
  if (desc_.tournament != nullptr) {
    cups = desc_.tournament->outlook().cups(*desc_.session);
  }
  ui.setSetting(ArenaOpenSetting,
                desc_.tournament != nullptr && desc_.tournament->outlook().arenaOpen());
  ui.setSetting(PartnerSetting,
                screens::NameKeys{desc_.species, nullptr, nullptr}.species(now.species));
  ui.setSetting(CupsSetting, static_cast<double>(cups.size()));
  for (std::size_t at = 0; at < cups.size(); ++at) {
    publishCup(ui, at, cups[at]);
  }
  publishDays(cups);
  publishEntry(cups, now);
  ui.setSetting(CalendarRevisionSetting, static_cast<double>(++revision_));
}

void CalendarPage::publishDays(const std::vector<OutlookCup>& cups) const {
  const auto* rules =
      desc_.tournament != nullptr ? desc_.tournament->tables().scheduleRules() : nullptr;
  const std::int32_t cycle = rules != nullptr ? rules->cycleDays : 1;
  const std::int32_t days = desc_.session->clock().rules().daysPerYear;
  desc_.ui->setSetting(DaysSetting, static_cast<double>(days));
  for (std::int32_t day = 0; day < days; ++day) {
    std::string held;
    for (std::size_t at = 0; at < cups.size(); ++at) {
      if (std::ranges::contains(cups[at].days, day % cycle)) {
        held += std::format("{}{}", held.empty() ? "" : ",", at);
      }
    }
    desc_.ui->setSetting(std::format("calendar.day.{}.cups", day + 1), held);
  }
}

void CalendarPage::publishEntry(const std::vector<OutlookCup>& cups, const Moment& now) const {
  const auto entered =
      now.entry ? std::ranges::find_if(cups,
                                       [&](const OutlookCup& cup) {
                                         return !cup.added && cup.index == now.entry->cup;
                                       })
                : cups.end();
  const bool held = entered != cups.end();
  desc_.ui->setSetting(SignedSetting, held ? static_cast<double>(entered - cups.begin()) : -1.0);
  desc_.ui->setSetting(SignedDaySetting, held ? static_cast<double>(now.entry->day + 1) : 0.0);
  const auto* rules =
      desc_.tournament != nullptr ? desc_.tournament->tables().scheduleRules() : nullptr;
  desc_.ui->setSetting(SignUpUntilSetting,
                       static_cast<double>(rules != nullptr ? rules->lastMinuteToday : 0));
  desc_.ui->setSetting(
      EnterUntilSetting,
      static_cast<double>(rules != nullptr && rules->notice ? rules->notice->lateMinute - 1 : 0));
}

} // namespace dwe::app
