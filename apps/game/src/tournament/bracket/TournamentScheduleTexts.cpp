#include <GameSession.hpp>
#include <LocalizationCatalog.hpp>
#include <NameKeys.hpp>
#include <PartnerView.hpp>
#include <ScreenSettings.hpp>
#include <StoryAdapter.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>

#include <array>
#include <format>
#include <utility>
#include <variant>
#include <vector>

#include "collections/CounterCupList.hpp"
#include "story_text_rows.hpp"
#include "tournament/bracket/TournamentScheduleState.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view ScheduleRevision = "tournament_schedule.revision";
constexpr std::string_view SchedulePrefix = "tournament_schedule.";
// The names the cups' texts and the questions fill ({tournament:pstat=3}: tournament_names).
constexpr std::string_view TournamentNamesBlock = "tournament_names";
constexpr std::string_view SchedulePartnerArgument = "partner";
constexpr std::string_view ScheduleTamerArgument = "tamer";
// The player's name is the species table's first name until the game names the player.
const char* schedulePhaseName(std::uint8_t phase) {
  constexpr std::array<const char*, 5> Names{"closed", "schedule", "peek", "question", "choice"};
  return phase < Names.size() ? Names.at(phase) : "?";
}

std::string scheduleSetting(std::string_view name) {
  return std::format("{}{}", SchedulePrefix, name);
}

// The rows of a box as settings: <box>.rows, <box>.<r>.runs and <box>.<r>.run.<k>.text/.color.
void addRows(screens::ScreenSettings& out, std::string_view box, const std::vector<TextRow>& rows) {
  out.push_back({.name = scheduleSetting(std::format("{}.rows", box)),
                 .value = static_cast<double>(rows.size())});
  for (std::size_t row = 0; row < rows.size(); ++row) {
    const TextRow& runs = rows[row];
    out.push_back({.name = scheduleSetting(std::format("{}.{}.runs", box, row)),
                   .value = static_cast<double>(runs.size())});
    for (std::size_t run = 0; run < runs.size(); ++run) {
      out.push_back({.name = scheduleSetting(std::format("{}.{}.run.{}.text", box, row, run)),
                     .value = runs[run].text});
      out.push_back({.name = scheduleSetting(std::format("{}.{}.run.{}.color", box, row, run)),
                     .value = static_cast<double>(runs[run].color)});
    }
  }
}

std::string partnerName(const TournamentScheduleScreenDesc& desc) {
  if (std::string name = desc.session->care().partnerView().nickname; !name.empty()) {
    return name;
  }
  const screens::NameKeys names{desc.species, nullptr, nullptr};
  return localization::tr(names.species(desc.session->care().partnerView().species));
}

std::vector<TextRow> infoRows(const TournamentScheduleScreenDesc& desc,
                              const ScheduleState& state) {
  std::vector<TextRow> rows;
  const std::string key = desc.tournament->registration().cupTextKey(
      state.phase == SchedulePhase::Peek && state.cell() ? state.cell()->cup : state.cup);
  if (!key.empty()) {
    appendPageRows(rows, localization::tr(key, colorArguments()));
  }
  return rows;
}

std::vector<TextRow> talkRows(const TournamentScheduleScreenDesc& desc,
                              const ScheduleState& state) {
  std::vector<TextRow> rows;
  const game::tournament::ScheduleRules& rules = *desc.tournament->tables().scheduleRules();
  const game::story::DialogueRules* dialogue =
      desc.story != nullptr ? &desc.story->dialogue().rules() : nullptr;
  std::string tamer = desc.session->progress().names().tamer;
  if (tamer.empty()) {
    tamer = localization::tr(screens::NameKeys{desc.species, nullptr, nullptr}.playerDefault());
  }
  // showMapHeadTextbox(2 or 3, pstat 254): the receptionist speaks; showMapheadSelection(4, 0xFD):
  // the player answers.
  const bool asking = state.phase == SchedulePhase::Question;
  std::string speaker;
  std::int64_t color = PageColor;
  if (asking) {
    if (!state.owner.empty()) {
      const screens::NameKeys names{desc.species, nullptr, nullptr};
      speaker = localization::tr(names.species(state.owner));
    }
    color = dialogue != nullptr ? dialogue->characterNameColor : PageColor;
  } else {
    speaker = tamer;
    color = dialogue != nullptr ? dialogue->playerNameColor : PageColor;
  }
  if (!speaker.empty()) {
    rows.push_back({TextRun{.text = std::move(speaker), .color = color}});
  }
  const std::int32_t line =
      asking ? (state.overlevel ? rules.askOverlevelLine : rules.askLine) : rules.choiceLine;
  const std::string key = desc.tournament->lines().lineKey(line);
  if (key.empty()) {
    return rows;
  }
  std::vector<localization::TextArgument> arguments = colorArguments();
  const std::string tournamentTag =
      std::format("tournament:pstat={}", desc.tournament->tables().cupVariable());
  arguments.push_back({.name = SchedulePartnerArgument, .value = partnerName(desc)});
  arguments.push_back({.name = ScheduleTamerArgument, .value = tamer});
  arguments.push_back({.name = tournamentTag,
                       .value = localization::tr(screens::mainLabelKey(
                           TournamentNamesBlock, static_cast<std::size_t>(state.cup)))});
  // The three names end in NameEnd, for the space after an inserted name (story_text_rows.hpp).
  for (auto argument = arguments.end() - 3; argument != arguments.end(); ++argument) {
    argument->value = endedName(argument->value);
  }
  appendPageRows(rows, localization::tr(key, arguments), spacesAfterNames(*desc.ui));
  return rows;
}

screens::ScreenSettings settings(const TournamentScheduleScreenDesc& desc,
                                 const ScheduleState& state) {
  screens::ScreenSettings out{
      {.name = scheduleSetting("phase"),
       .value = std::string{schedulePhaseName(std::to_underlying(state.phase))}},
  };
  if (state.phase == SchedulePhase::Closed) {
    return out;
  }
  const game::tournament::ScheduleRules& rules = *desc.tournament->tables().scheduleRules();
  out.push_back({.name = scheduleSetting("title"),
                 .value = localization::tr(desc.tournament->lines().lineKey(rules.titleLine))});
  out.push_back({.name = scheduleSetting("pack_cups"),
                 .value = state.phase == SchedulePhase::Schedule && addsPackCups(desc.tournament)});
  out.push_back({.name = scheduleSetting("column"), .value = static_cast<double>(state.column)});
  out.push_back({.name = scheduleSetting("row"), .value = static_cast<double>(state.row)});
  for (std::size_t column = 0; column < game::tournament::ScheduleDays; ++column) {
    // buildScheduleLabels: each day of the cycle from 1.
    const std::int32_t day =
        ((state.schedule.firstDay + static_cast<std::int32_t>(column)) % rules.cycleDays) + 1;
    out.push_back(
        {.name = scheduleSetting(std::format("day.{}", column)), .value = std::to_string(day)});
    for (std::size_t row = 0; row < game::tournament::ScheduleRows; ++row) {
      const std::optional<game::tournament::ScheduleCell>& entry = state.schedule.days[column][row];
      // buildScheduleEntries: colour 3 for a cup that cannot be entered, 7 for an overlevel one.
      std::string cellState;
      if (entry) {
        cellState = !entry->enterable() ? "closed" : (entry->overlevel ? "overlevel" : "open");
      }
      out.push_back({.name = scheduleSetting(std::format("cell.{}.{}.grade", column, row)),
                     .value = entry ? desc.tournament->lines().grade(entry->cup) : std::string{}});
      out.push_back({.name = scheduleSetting(std::format("cell.{}.{}.state", column, row)),
                     .value = std::move(cellState)});
    }
  }
  const bool infoShown = state.phase != SchedulePhase::Schedule;
  addRows(out, "info", infoShown ? infoRows(desc, state) : std::vector<TextRow>{});
  const bool talking =
      state.phase == SchedulePhase::Question || state.phase == SchedulePhase::Choice;
  const std::vector<TextRow> talk = talking ? talkRows(desc, state) : std::vector<TextRow>{};
  addRows(out, "talk", talk);
  // The selection's cursor, under the speaker's row.
  out.push_back({.name = scheduleSetting("talk_cursor"),
                 .value = state.phase == SchedulePhase::Choice
                              ? static_cast<double>(1 + state.choice)
                              : -1.0});
  return out;
}

} // namespace

void publishSchedule(const TournamentScheduleScreenDesc& desc, const ScheduleState& state) {
  screens::publish(*desc.ui, settings(desc, state), ScheduleRevision);
}

} // namespace dwe::app
