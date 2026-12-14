#include "CupListPublisher.hpp"

#include <DigimonTable.hpp>
#include <GameSession.hpp>
#include <PartnerState.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>

#include <array>
#include <string>
#include <vector>

#include "MedalGridSettings.hpp"

namespace dwe::app {

namespace {

using collection_settings::cupKey;
using game::collections::CupDefinition;
using game::collections::CupListRow;

constexpr std::array<std::string_view, 3> CurlingModeNames{"singles", "doubles", "free_for_all"};

template <typename Name>
std::string namesOf(const std::vector<std::int32_t>& numbers, Name name) {
  std::string joined;
  for (const std::int32_t number : numbers) {
    joined += joined.empty() ? "" : ",";
    joined += name(number);
  }
  return joined;
}

void publishEntry(ui::Ui& ui, std::size_t at, const CupDefinition& cup) {
  const bool hasEntry = cup.entry.has_value();
  ui.setSetting(cupKey(at, "entry"), hasEntry);
  const auto& rules = hasEntry ? *cup.entry : game::collections::CupEntryRules{};
  ui.setSetting(cupKey(at, "stages"), namesOf(rules.stages, game::collections::stageName));
  ui.setSetting(cupKey(at, "attributes"),
                namesOf(rules.attributes, game::collections::attributeName));
  ui.setSetting(cupKey(at, "specialties"),
                namesOf(rules.specialties, game::collections::specialtyName));
  ui.setSetting(cupKey(at, "species"), static_cast<double>(rules.species.size()));
  const bool curling = cup.game == game::collections::CupGame::Curling;
  ui.setSetting(cupKey(at, "curling"), curling);
  ui.setSetting(cupKey(at, "mode"),
                cup.curling
                    ? std::string{CurlingModeNames.at(static_cast<std::size_t>(cup.curling->mode))}
                    : std::string{});
  ui.setSetting(cupKey(at, "teams"), static_cast<double>(cup.curling ? cup.curling->teams : 0));
}

void publishRow(ui::Ui& ui, std::size_t at, const CupListRow& row) {
  const CupDefinition& cup = *row.cup;
  ui.setSetting(cupKey(at, "id"), cup.id);
  ui.setSetting(cupKey(at, "name"), cup.name);
  ui.setSetting(cupKey(at, "grade"), cup.grade);
  ui.setSetting(cupKey(at, "banner"), cup.banner.empty() ? std::string{} : "/" + cup.banner);
  ui.setSetting(cupKey(at, "added"), cup.added);
  ui.setSetting(cupKey(at, "won"), row.won);
  ui.setSetting(cupKey(at, "today"), row.today);
  ui.setSetting(cupKey(at, "tomorrow"), row.tomorrow);
  ui.setSetting(cupKey(at, "admits"), row.admitsPartner);
  publishEntry(ui, at, cup);
}

game::collections::CupListFacts listFacts(const CupListSources& sources) {
  const auto& tables = sources.tournament->tables();
  const auto* schedule = tables.scheduleRules();
  const auto* table = tables.table();
  const std::int32_t cycle = schedule != nullptr ? schedule->cycleDays : 1;
  const std::int32_t today = sources.session != nullptr ? sources.session->clock().time().day : 0;
  const auto entrant = cupPartnerEntrant(sources.session, sources.species);
  return {.cycleDay = cycle > 0 ? today % cycle : 0,
          .cycleDays = cycle,
          .schedule = table != nullptr ? std::span{table->days}
                                       : std::span<const std::vector<std::int32_t>>{},
          .won = [tournament = sources.tournament](
                     const CupDefinition& cup) { return tournament->cupWon(cup.id); },
          .admits =
              [entrant](const CupDefinition& cup) {
                return entrant &&
                       (cup.entry ? game::collections::admits(*cup.entry, *entrant) : cup.added);
              }};
}

} // namespace

std::optional<game::collections::CupEntrant>
cupPartnerEntrant(const session::GameSession* session, const assets::DigimonTable* species) {
  if (session == nullptr || species == nullptr || !session->playing()) {
    return std::nullopt;
  }
  const assets::DigimonRow* row = species->find(session->partner().state().species);
  if (row == nullptr) {
    return std::nullopt;
  }
  return game::collections::CupEntrant{.species = row->id,
                                       .stage = row->level,
                                       .attribute = row->type,
                                       .specialty = row->special.front()};
}

void publishCupList(ui::Ui& ui, const CupListSources& sources,
                    game::collections::CupFilter filter) {
  std::vector<CupListRow> rows;
  if (sources.tournament != nullptr) {
    rows = game::collections::listCups(sources.tournament->tables().cups(), listFacts(sources),
                                       filter);
  }
  for (std::size_t at = 0; at < rows.size(); ++at) {
    publishRow(ui, at, rows[at]);
  }
  ui.setSetting(collection_settings::CupFilter, std::string{game::collections::filterName(filter)});
  ui.setSetting(collection_settings::CupCount, static_cast<double>(rows.size()));
}

} // namespace dwe::app
