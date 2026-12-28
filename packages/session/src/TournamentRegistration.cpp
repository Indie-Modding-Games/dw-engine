#include <BattleAdapter.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <TournamentLookups.hpp>
#include <TournamentRegistration.hpp>
#include <TournamentTables.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

// The cup variable's value with no cup picked (initTournamentSchedule: writePStat(3, 0xFF)).
constexpr std::uint8_t NoCup = 0xFF;

using game::tournament::CupData;

// Every cup the schedule names, read once from the active map's script, with its text's key.
class CupReader {
public:
  CupReader(const core::YamlNode& listing, std::uint16_t script,
            std::map<std::int32_t, std::string>& texts)
      : listing_(&listing), script_(script), texts_(&texts) {}

  const CupData* of(std::int32_t cup) {
    auto [found, added] = cups_.try_emplace(cup);
    if (!added) {
      return found->second ? &*found->second : nullptr;
    }
    auto data = game::tournament::cupDataOf(*listing_, cup);
    if (!data) {
      core::logWarning("[port:tournament] getCupDataJumpTable (tournament.c:146): {}",
                       data.error().message);
      return nullptr;
    }
    if (data->textAt) {
      (*texts_)[cup] = std::format("story_{:03}.text.{:04x}", script_, *data->textAt);
    }
    found->second = std::move(*data);
    return &*found->second;
  }

private:
  const core::YamlNode* listing_;
  std::uint16_t script_;
  std::map<std::int32_t, std::string>* texts_;
  std::map<std::int32_t, std::optional<CupData>> cups_;
};

game::tournament::ScheduleFacts scheduleFacts(const game::tournament::TournamentRules& rules,
                                              const game::tournament::ScheduleRules& schedule,
                                              CupReader& cups,
                                              const game::tournament::CupOpening& opening,
                                              std::int32_t species, const ruleset::GameTime& now) {
  const auto lists = [&cups, species](std::int32_t cup, auto member) {
    const CupData* data = cups.of(cup);
    return data != nullptr && std::ranges::contains(data->*member, species);
  };
  return game::tournament::ScheduleFacts{
      .day = now.day,
      .minuteOfDay = (now.hour * 60) + now.minute,
      .open =
          [&rules, &schedule, &cups, &opening](std::int32_t cup) {
            const CupData* data = cups.of(cup);
            return data != nullptr && game::tournament::cupOpen(rules, schedule, *data, opening);
          },
      .eligible = [lists](std::int32_t cup) { return lists(cup, &CupData::eligible); },
      .overlevel = [lists](std::int32_t cup) { return lists(cup, &CupData::overlevel); }};
}

// What the reminder looks at this frame; none when the partner's species or the entry's
// variables are unknown.
std::optional<game::tournament::EntryFacts>
entryFacts(GameSession& session, StoryAdapter& stories, const BattleAdapter& battle,
           const game::tournament::ScheduleRules& schedule) {
  game::story::StoryState& story = stories.state();
  const assets::DigimonRow* partner = tournamentPartnerRow(battle, session);
  const auto day = story.variable(schedule.dayVariable);
  const auto species = story.variable(schedule.speciesVariable);
  if (partner == nullptr || !day || !species) {
    return std::nullopt;
  }
  game::tournament::EntryFacts facts{
      .species = partner->index,
      .enteredSpecies = static_cast<std::int32_t>(*species),
      .day = session.clock().time().day,
      .enteredDay = static_cast<std::int32_t>(*day),
      .minutes = (session.clock().time().hour * 60) + session.clock().time().minute,
      .idle = !stories.scriptRunning() && session.field().playerFree() &&
              session.field().careContext().partnerNormal,
  };
  for (std::size_t i = 0; i < facts.remindersLeft.size() && i < schedule.registeredTriggers.size();
       ++i) {
    const auto set = story.trigger(schedule.registeredTriggers.at(i));
    facts.remindersLeft.at(i) = set && *set;
  }
  return facts;
}

void logReminder(const game::tournament::EntryReminder& reminder, std::int32_t cleared) {
  using Kind = game::tournament::EntryReminder::Kind;
  core::logInfo("[port:tournament] updateTournamentRegistration (tournament.c:{}): {} section {}, "
                "trigger {} cleared",
                reminder.kind == Kind::Reminded ? 116
                : reminder.kind == Kind::Missed ? 97
                                                : 56,
                reminder.kind == Kind::Reminded ? "reminder"
                : reminder.kind == Kind::Missed ? "missed cup"
                                                : "another partner, no",
                reminder.section, cleared);
}

} // namespace

bool TournamentRegistration::registered() const {
  const game::tournament::TournamentRules* rules = tables_->rules();
  if (rules == nullptr || desc_.story == nullptr) {
    return false;
  }
  const auto set = desc_.story->state().trigger(rules->registeredTrigger);
  return set && *set;
}

std::optional<CupEntry> TournamentRegistration::entry(std::int32_t daysPerYear) const {
  const game::tournament::ScheduleRules* schedule = tables_->scheduleRules();
  if (!registered() || schedule == nullptr || daysPerYear <= 0) {
    return std::nullopt;
  }
  const game::story::StoryState& story = desc_.story->state();
  const auto cup = story.variable(tables_->rules()->cupVariable);
  const auto day = story.variable(schedule->dayVariable);
  if (!cup || !day) {
    return std::nullopt;
  }
  return CupEntry{.cup = *cup, .day = (*day & ~schedule->tomorrowFlag) % daysPerYear};
}

core::Result<game::tournament::Schedule>
TournamentRegistration::openSchedule(GameSession& session) {
  const game::tournament::TournamentRules* rules = tables_->rules();
  const game::tournament::ScheduleRules* schedule = tables_->scheduleRules();
  if (rules == nullptr || schedule == nullptr || tables_->table() == nullptr ||
      desc_.story == nullptr || !tournamentSpeciesReady(desc_.battle)) {
    return core::fail("there are no registration rules");
  }
  game::story::StoryState& story = desc_.story->state();
  if (auto cleared = story.setVariable(rules->cupVariable, NoCup); !cleared) {
    return std::unexpected{cleared.error()};
  }
  auto listing = tournamentMapListing(*desc_.files, desc_.story);
  if (!listing) {
    return std::unexpected{listing.error()};
  }
  auto partner = knownTournamentPartnerRow(*desc_.battle, session);
  if (!partner) {
    return std::unexpected{partner.error()};
  }
  cupTexts_.clear();
  CupReader cups{listing->second, listing->first, cupTexts_};
  const std::vector<std::int32_t> local =
      game::tournament::sectionList(listing->second, schedule->localListSection);
  const auto trigger = [&story](std::int32_t number) {
    const auto set = story.trigger(number);
    return set && *set;
  };
  const game::tournament::CupOpening opening{.trigger = trigger, .localList = local};
  const ruleset::GameTime now = session.clock().time();
  game::tournament::Schedule built = game::tournament::buildSchedule(
      *schedule, *tables_->table(),
      scheduleFacts(*rules, *schedule, cups, opening, (*partner)->index, now));
  core::logDebug("[port:tournament] initTournamentSchedule (dget.c:664): day {}, {:02}:{:02}",
                 now.day, now.hour, now.minute);
  return built;
}

std::string TournamentRegistration::cupTextKey(std::int32_t cup) const {
  const auto found = cupTexts_.find(cup);
  return found != cupTexts_.end() ? found->second : std::string{};
}

core::Result<void> TournamentRegistration::chooseCup(std::int32_t cup) {
  const game::tournament::TournamentRules* rules = tables_->rules();
  if (rules == nullptr || desc_.story == nullptr) {
    return core::fail("there are no tournament rules");
  }
  return desc_.story->state().setVariable(rules->cupVariable, static_cast<std::uint8_t>(cup));
}

core::Result<void> TournamentRegistration::markOverlevel(bool overlevel) {
  const game::tournament::ScheduleRules* schedule = tables_->scheduleRules();
  if (schedule == nullptr || desc_.story == nullptr) {
    return core::fail("there are no registration rules");
  }
  return desc_.story->state().setTrigger(schedule->overlevelTrigger, overlevel);
}

core::Result<void> TournamentRegistration::enter(GameSession& session, std::size_t column) {
  const game::tournament::TournamentRules* rules = tables_->rules();
  const game::tournament::ScheduleRules* schedule = tables_->scheduleRules();
  if (rules == nullptr || schedule == nullptr || desc_.story == nullptr ||
      !tournamentSpeciesReady(desc_.battle)) {
    return core::fail("there are no registration rules");
  }
  game::story::StoryState& story = desc_.story->state();
  if (auto set = story.setTrigger(rules->registeredTrigger, true); !set) {
    return set;
  }
  for (const std::int32_t trigger : schedule->registeredTriggers) {
    if (auto set = story.setTrigger(trigger, true); !set) {
      return set;
    }
  }
  const std::int32_t day =
      game::tournament::entryDay(*schedule, session.clock().time().day, column);
  if (auto written = story.setVariable(schedule->dayVariable, static_cast<std::uint8_t>(day));
      !written) {
    return written;
  }
  auto partner = knownTournamentPartnerRow(*desc_.battle, session);
  if (!partner) {
    return std::unexpected{partner.error()};
  }
  const std::int32_t species = (*partner)->index;
  if (auto written =
          story.setVariable(schedule->speciesVariable, static_cast<std::uint8_t>(species));
      !written) {
    return written;
  }
  core::logInfo("[port:tournament] initTournamentSchedule (dget.c:722): entered for day {:#x}, "
                "species {}",
                day, species);
  return {};
}

void TournamentRegistration::remind(GameSession& session) {
  const game::tournament::TournamentRules* rules = tables_->rules();
  const game::tournament::ScheduleRules* schedule = tables_->scheduleRules();
  if (rules == nullptr || schedule == nullptr || !schedule->notice || desc_.story == nullptr ||
      !tournamentSpeciesReady(desc_.battle) || !registered()) {
    return;
  }
  const auto facts = entryFacts(session, *desc_.story, *desc_.battle, *schedule);
  if (!facts) {
    return;
  }
  using Kind = game::tournament::EntryReminder::Kind;
  const game::tournament::EntryReminder reminder =
      game::tournament::entryReminder(*schedule, *facts);
  if (reminder.kind == Kind::None) {
    return;
  }
  if (reminder.kind != Kind::Dropped) {
    const game::story::SectionRef section{.script = game::story::MapHeadScript,
                                          .section = static_cast<std::uint16_t>(reminder.section)};
    if (desc_.story->request(section, game::story::StartTiming::NextFrame) !=
        game::story::RequestOutcome::Accepted) {
      return;
    }
  }
  const std::int32_t cleared =
      reminder.kind == Kind::Reminded ? reminder.trigger : rules->registeredTrigger;
  if (auto unset = desc_.story->state().setTrigger(cleared, false); !unset) {
    core::logWarning("{}", unset.error().message);
  }
  logReminder(reminder, cleared);
}

} // namespace dwe::session
