#include <BattleMoves.hpp>
#include <BattleView.hpp>
#include <DigimonTable.hpp>
#include <NameKeys.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "versus/match/VersusFlowState.hpp"

namespace dwe::app::versus_flow {
namespace {

using game::battle::Command;
using game::versus::RoundResult;
using game::versus::Side;
using net::RoomPhase;

// vs_hud.c: VS_tickCommandMenu turns VS_COMMAND_MENU_BLINK every 8 frames.
constexpr std::int64_t BlinkFrames = 8;

// Adds one setting to the document's.
struct Add {
  screens::ScreenSettings& out;

  void operator()(std::string name, ui::UiValue value) const {
    out.push_back({.name = std::move(name), .value = std::move(value)});
  }
};

std::string_view viewName(View view) {
  switch (view) {
  case View::Menu:
    return "menu";
  case View::HostSetup:
    return "host_setup";
  case View::Hosting:
    return "hosting";
  case View::JoinEntry:
    return "join_entry";
  case View::Joining:
    return "joining";
  case View::SavePick:
    return "save_pick";
  case View::Lineup:
    return "lineup";
  case View::WaitingLineup:
    return "waiting_lineup";
  case View::Match:
    return "match";
  case View::Intermission:
    return "intermission";
  case View::Result:
    return "result";
  case View::Error:
    return "error";
  }
  return "menu";
}

// How a battle's result reads for this side.
std::string_view resultFor(RoundResult result, Side side) {
  if (result == RoundResult::BothLost) {
    return "draw";
  }
  const bool hostWon = result == RoundResult::HostWon;
  return hostWon == (side == Side::Host) ? "won" : "lost";
}

// vs_hud.c: what each side's HUD shows (VS_renderFighterStatusBars, VS_renderFighterHPBar,
// VS_renderCommandMenu, VS_renderMoveName): the bars and their numbers, the finisher's letters, and
// the command strip with its icons, the hovered one and its name. The rival's hovered command is
// not sent over the network: its strip shows its current command hovered.
void addHud(const VersusFlowState& s, screens::ScreenSettings& out) {
  const Add add{out};
  const session::BattleAdapter& battles = *s.desc.battles;
  const screens::NameKeys names{battles.tables().species().table(), nullptr,
                                &battles.tables().catalog()};
  const game::battle::Battle& battle = *s.series->battle();
  const game::battle::BattleState& state = battle.state();
  add("versus.blink", (s.shownFrames / BlinkFrames) % 2 == 1);
  for (game::battle::FighterId id = 0; id < state.fighters.size() && id < 2; ++id) {
    const game::battle::Fighter& fighter = state.fighters.at(id);
    const std::string prefix = std::format("versus.f.{}.", id);
    add(prefix + "hp", static_cast<double>(std::max(fighter.hp, 0)));
    add(prefix + "max_hp", static_cast<double>(fighter.combatant.stats.maxHp));
    add(prefix + "mp", static_cast<double>(std::max(fighter.mp, 0)));
    add(prefix + "max_mp", static_cast<double>(fighter.combatant.stats.maxMp));
    // VS_renderFighterHPBar: one letter of "FINISH!!" per sixth of the gauge.
    add(prefix + "segments",
        static_cast<double>(
            fighter.finisherGoal > 0
                ? std::clamp(fighter.finisherProgress * 6 / fighter.finisherGoal, 0, 6)
                : 0));
    add(prefix + "finisher_ready",
        fighter.finisherGoal > 0 && fighter.finisherProgress >= fighter.finisherGoal);
    const std::vector<Command>& menu = battle.menuOf(id);
    const bool local = id == s.series->localFighter();
    std::int32_t hovered = static_cast<std::int32_t>(menu.size()) - 1;
    if (local) {
      hovered = s.menu.cursor;
    } else if (const auto found = std::ranges::find(menu, state.commandsOf(id).current);
               found != menu.end() && found != menu.begin()) {
      hovered = static_cast<std::int32_t>(std::distance(menu.begin(), found));
    }
    add(prefix + "menu", static_cast<double>(menu.size()));
    add(prefix + "hover", static_cast<double>(hovered));
    for (std::size_t index = 0; index < menu.size(); ++index) {
      add(std::format("{}menu.{}.icon", prefix, index),
          screens::commandIconOf(menu.at(index), fighter, battle.moves()));
      add(std::format("{}menu.{}.icon_image", prefix, index),
          screens::commandIconImageOf(menu.at(index), fighter, battle.moves(),
                                      battle.rules().affinity));
    }
    std::string name;
    if (hovered >= 0 && static_cast<std::size_t>(hovered) < menu.size()) {
      const Command command = menu.at(static_cast<std::size_t>(hovered));
      // vs_main.c: VS_COMMAND_NAMES: the versus' own names of the commands ("Auto",
      // "Defensive"); a technique goes by its move's name.
      name = command < Command::Technique1
                 ? std::format("versus.command.{}", static_cast<std::int32_t>(command))
                 : screens::commandLabelOf(command, fighter, names);
    }
    add(prefix + "command_name", name);
  }
}

// vs_scene.c: VS_renderVersusIntro: the score screen's rows (each battle's fighters and result),
// the sliding row, the round's flash and each side's wins and losses.
void addScore(const VersusFlowState& s, screens::ScreenSettings& out) {
  const Add add{out};
  const game::versus::VersusLink& link = s.series->link();
  const auto& results = link.series().results();
  add("versus.score.round", static_cast<double>(s.score->round()));
  add("versus.score.offset", static_cast<double>(s.score->offset()));
  add("versus.score.flash", s.score->flash());
  add("versus.score.black", static_cast<double>(s.score->black()));
  add("versus.score.results", static_cast<double>(results.size()));
  for (std::size_t index = 0; index < results.size(); ++index) {
    const RoundResult result = results.at(index);
    add(std::format("versus.score.result.{}", index),
        std::string{result == RoundResult::HostWon    ? "host"
                    : result == RoundResult::GuestWon ? "guest"
                                                      : "draw"});
  }
  const assets::DigimonTable* species = s.desc.battles->tables().species().table();
  for (const Side side : {Side::Host, Side::Guest}) {
    const std::size_t slot = side == Side::Host ? 0 : 1;
    std::int32_t losses = 0;
    for (const RoundResult result : results) {
      const bool won = (result == RoundResult::HostWon) == (side == Side::Host) &&
                       result != RoundResult::BothLost;
      losses += won ? 0 : 1;
    }
    add(std::format("versus.score.wins.{}", slot), static_cast<double>(link.series().wins(side)));
    add(std::format("versus.score.losses.{}", slot), static_cast<double>(losses));
    // VS_renderFighterNamePlate: each battle's fighter by its face (STDDAT\16TAISEN.TIM, by the
    // species' number).
    const auto& lineup = link.lineup(side);
    for (std::int32_t index = 0; lineup && index < seriesLength(s); ++index) {
      std::int32_t number = 0;
      if (static_cast<std::size_t>(index) < lineup->size() && species != nullptr) {
        const std::string& id = lineup->at(static_cast<std::size_t>(index)).species;
        if (const assets::DigimonRow* row = species->find(id)) {
          number = row->index;
        }
      }
      add(std::format("versus.score.face.{}.{}", slot, index), static_cast<double>(number));
    }
  }
}

screens::NameKeys namesOf(const VersusFlowState& s) {
  const session::BattleAdapter* battles = s.desc.battles;
  return {battles != nullptr ? battles->tables().species().table() : nullptr, nullptr,
          battles != nullptr ? &battles->tables().catalog() : nullptr};
}

void addSetup(const VersusFlowState& s, const Add& add) {
  const session::BattleAdapter* battles = s.desc.battles;
  const auto* rules = battles != nullptr ? &battles->tables().rules() : nullptr;
  const auto choices = rules != nullptr && rules->versus ? rules->versus->series.size() : 0;
  const auto arenas = rules != nullptr && rules->versus ? rules->versus->arenas.size() : 0;
  add("versus.choice", static_cast<double>(s.menu.seriesChoice));
  add("versus.choices", static_cast<double>(choices));
  add("versus.arena", static_cast<double>(arenaOf(s)));
  add("versus.arena_choice", static_cast<double>(s.menu.arenaChoice));
  add("versus.arenas", static_cast<double>(arenas));
}

// How far the connection got, by the room's phase: the host's room being made, the host waiting in
// it for a guest, then the route between them.
void addLinking(const VersusFlowState& s, const Add& add) {
  const RoomPhase phase = s.room ? s.room->phase() : RoomPhase::Connecting;
  std::string stage = "connecting";
  if (s.view == View::Hosting && phase == RoomPhase::Connecting) {
    stage = "creating";
  } else if (s.view == View::Hosting && phase == RoomPhase::Open) {
    stage = "waiting";
  }
  add("versus.code", s.room ? s.room->code() : std::string{});
  add("versus.stage", stage);
}

void addSaves(const VersusFlowState& s, const Add& add) {
  const std::vector<VersusSave>& saves = s.menu.saves;
  add("versus.saves", static_cast<double>(saves.size()));
  for (std::size_t index = 0; index < saves.size(); ++index) {
    const VersusSave& save = saves.at(index);
    add(screens::listEntryName("versus.save", index, "player"), save.player);
    add(screens::listEntryName("versus.save", index, "nickname"), save.nickname);
    add(screens::listEntryName("versus.save", index, "partners"),
        static_cast<double>(save.partners.size()));
    add(screens::listEntryName("versus.save", index, "usable"), enoughPartners(s, save));
  }
}

void addLineup(const VersusFlowState& s, const Add& add) {
  const screens::NameKeys names = namesOf(s);
  const std::vector<std::int32_t>& picks = s.menu.picks;
  const auto& partners = s.menu.saves.at(static_cast<std::size_t>(s.menu.save)).partners;
  add("versus.partners", static_cast<double>(partners.size()));
  for (std::size_t index = 0; index < partners.size(); ++index) {
    const session::RegisteredPartner& partner = partners.at(index);
    add(screens::listEntryName("versus.partner", index, "name"), partner.name);
    add(screens::listEntryName("versus.partner", index, "species"), names.species(partner.species));
    add(screens::listEntryName("versus.partner", index, "stats"),
        std::format("{} / {} / {} / {} / {} / {}", partner.hp, partner.mp, partner.offense,
                    partner.defense, partner.speed, partner.brains));
    add(screens::listEntryName("versus.partner", index, "picked"),
        std::ranges::contains(picks, static_cast<std::int32_t>(index)));
  }
  add("versus.picks", static_cast<double>(picks.size()));
  for (std::size_t index = 0; index < picks.size(); ++index) {
    add(screens::listEntryName("versus.pick", index, "name"),
        partners.at(static_cast<std::size_t>(picks.at(index))).name);
  }
}

void addLog(const VersusFlowState& s, const Add& add) {
  add("versus.log", static_cast<double>(s.log.size()));
  for (std::size_t index = 0; index < s.log.size(); ++index) {
    const VersusLogLine& line = s.log.at(index);
    add(screens::listEntryName("versus.log", index, "key"), line.key);
    add(screens::listEntryName("versus.log", index, "who"), line.who);
    add(screens::listEntryName("versus.log", index, "what"), line.what);
    add(screens::listEntryName("versus.log", index, "amount"), static_cast<double>(line.amount));
  }
}

void addMatch(const VersusFlowState& s, screens::ScreenSettings& out) {
  if (!s.series || s.series->battle() == nullptr) {
    return;
  }
  const Add add{out};
  const game::versus::VersusLink& link = s.series->link();
  const game::battle::BattleState& state = s.series->battle()->state();
  const Side side = link.side();
  const auto& results = link.series().results();
  const auto round = static_cast<std::size_t>(link.series().round());
  // The battle on screen: the one that runs, or the one just counted.
  const std::size_t shown = s.view == View::Match ? round : (round == 0 ? 0 : round - 1);
  add("versus.local", static_cast<double>(s.series->localFighter()));
  add("versus.round", static_cast<double>(shown + 1));
  add("versus.wins.0", static_cast<double>(link.series().wins(Side::Host)));
  add("versus.wins.1", static_cast<double>(link.series().wins(Side::Guest)));
  add("versus.clock",
      static_cast<double>(state.matchClock ? state.matchClock->seconds : std::int32_t{0}));
  add("versus.stalled", s.stalledFrames >= StalledFrames);
  add("versus.leave_asked", s.leaveFrames > 0);
  addHud(s, out);
  addLog(s, add);
  add("versus.results", static_cast<double>(results.size()));
  for (std::size_t index = 0; index < results.size(); ++index) {
    add(screens::listEntryName("versus.result", index, "outcome"),
        std::string{resultFor(results.at(index), side)});
  }
  if (s.view == View::Result) {
    const auto winner = link.series().winner();
    add("versus.winner", std::string{!winner ? "draw" : *winner == side ? "you" : "rival"});
  }
}

} // namespace

screens::ScreenSettings settings(const VersusFlowState& s) {
  screens::ScreenSettings out{
      {.name = "versus.view", .value = std::string{viewName(s.view)}},
      {.name = "versus.cursor", .value = static_cast<double>(s.menu.cursor)},
      {.name = "versus.battles", .value = static_cast<double>(seriesLength(s))},
  };
  const Add add{out};
  switch (s.view) {
  case View::HostSetup:
    addSetup(s, add);
    break;
  case View::Hosting:
  case View::Joining:
    addLinking(s, add);
    break;
  case View::JoinEntry:
    add("versus.typed", s.menu.typed);
    add("versus.bad_entry", s.menu.badEntry);
    break;
  case View::SavePick:
    addSaves(s, add);
    break;
  case View::Lineup:
    addLineup(s, add);
    break;
  case View::Match:
  case View::Intermission:
  case View::Result:
    addMatch(s, out);
    break;
  case View::Error:
    add("versus.error_key", s.error.key);
    add("versus.error_detail", s.error.detail);
    add("versus.error_species", s.error.species);
    break;
  case View::Menu:
  case View::WaitingLineup:
    break;
  }
  if (s.view == View::Intermission && s.scoring) {
    addScore(s, out);
  }
  if (s.desc.view != nullptr) {
    s.desc.view->addSettings(out);
  }
  return out;
}

} // namespace dwe::app::versus_flow
