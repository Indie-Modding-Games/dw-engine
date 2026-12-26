#pragma once

#include <BattleState.hpp>
#include <RoomSession.hpp>
#include <SessionVersusSeries.hpp>
#include <TournamentMatchShow.hpp>

#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "versus/match/VersusFlowDesc.hpp"

namespace dwe::app {

// The screens of the versus flow, in the order a series goes through them.
enum class VersusView : std::uint8_t {
  Menu,
  HostSetup,
  Hosting,
  JoinEntry,
  Joining,
  SavePick,
  Lineup,
  WaitingLineup,
  Match,
  Intermission,
  Result,
  Error,
};

// A line of the battle's log: a text key and its names and number.
struct VersusLogLine {
  std::string key;
  std::string who;
  std::string what;
  std::int32_t amount = 0;
};

// What the player picks before a series: the cursor, the host's setup, the guest's code and the
// save and partners it brings.
struct VersusMenu {
  std::int32_t cursor = 0;
  // The series length the host picks, by its place in the rules' series, and its arena, by its
  // place in the rules' versus arenas.
  std::int32_t seriesChoice = 0;
  std::int32_t arenaChoice = 0;
  std::string typed;
  // A code that cannot be one, shown under the entry.
  bool badEntry = false;
  std::vector<VersusSave> saves;
  std::int32_t save = 0;
  // The picked partners, by their row in the save's registered partners.
  std::vector<std::int32_t> picks;
};

// Why a series ended early: its text key, what the log says of it and the name of the species it
// is about, if any.
struct VersusError {
  std::string key;
  std::string detail;
  std::string species;
};

// What VersusFlow keeps (VersusFlow.cpp and the VersusFlow*.cpp beside it).
struct VersusFlowState {
  explicit VersusFlowState(VersusFlowDesc flowDesc) : desc{std::move(flowDesc)} {}

  VersusFlowDesc desc;
  VersusView view = VersusView::Menu;
  std::optional<bool> outcome;
  bool closed = false;
  VersusMenu menu;
  // The link before the series: the series refers to it, so it goes after it.
  std::unique_ptr<net::PeerLink> link;
  std::optional<session::VersusSeries> series;
  // Versus rooms are reached by their code only, so the room sends the directory nothing.
  std::optional<net::RoomSession> room;
  std::int64_t ticks = 0;
  // Battle frames in a row with no tick played: the other machine is behind.
  std::int32_t stalledFrames = 0;
  // Frames the result of a battle stays before the next one starts.
  std::int32_t intermissionFrames = 0;
  // A first cancel in a battle asks for a second to leave; the frames it waits for it.
  std::int32_t leaveFrames = 0;
  // A confirm pressed since the last battle frame, for what the view presents.
  bool confirmed = false;
  // The battle frames a battle has shown (vs_hud.c: VS_COMMAND_MENU_BLINK turns every 8).
  std::int64_t shownFrames = 0;
  // The score screen on show, with a view: before the first battle, between two and at the end.
  std::optional<game::tournament::VersusScoreShow> score;
  bool scoring = false;
  // The last lines of what happened in the battle.
  std::deque<VersusLogLine> log;
  VersusError error;
};

namespace versus_flow {

using View = VersusView;

// A second of battle frames with nothing from the other machine shows that it waits for it.
inline constexpr std::int32_t StalledFrames = 20;

// VersusFlow.cpp: the series' steps.
void reset(VersusFlowState& s);
[[nodiscard]] std::int32_t seriesLength(const VersusFlowState& s);
[[nodiscard]] std::int32_t arenaOf(const VersusFlowState& s);
[[nodiscard]] bool enoughPartners(const VersusFlowState& s, const VersusSave& save);
void moveCursor(VersusFlowState& s, std::int32_t step, std::int32_t count);
void leave(VersusFlowState& s);
void fail(VersusFlowState& s, std::string key, std::string detail = {});
void startHosting(VersusFlowState& s);
void startJoining(VersusFlowState& s);
void enterSavePick(VersusFlowState& s);
void pickPartner(VersusFlowState& s);
void startBattle(VersusFlowState& s);
void startScore(VersusFlowState& s, game::tournament::VersusScoreShow::Moment moment);
[[nodiscard]] std::vector<game::battle::Command> localMenu(const VersusFlowState& s);

// VersusFlowInput.cpp: the document's actions and the keyboard's text.
void act(VersusFlowState& s, std::string_view action);
void type(VersusFlowState& s, std::string_view text, bool enter);

// VersusFlowTick.cpp: the network and the battle frames.
void tick(VersusFlowState& s, net::Millis now);

// VersusFlowSettings.cpp: what the document shows.
[[nodiscard]] screens::ScreenSettings settings(const VersusFlowState& s);

} // namespace versus_flow

} // namespace dwe::app
