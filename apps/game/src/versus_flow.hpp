#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/battle/events.hpp>
#include <dwe/game/tournament/match_show.hpp>
#include <dwe/game/versus/protocol.hpp>
#include <dwe/net/peer_link.hpp>
#include <dwe/net/room_session.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/battle_registry.hpp>
#include <dwe/session/versus_series.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

// A save a versus player can bring partners from: what the list shows of it and its registered
// partners.
struct VersusSave {
  // The player's name and the partner's nickname, as the save's summary has them.
  std::string player;
  std::string nickname;
  std::vector<session::RegisteredPartner> partners;
};

// What shows the series' battles besides the document: the arena with both fighters
// (versus_arena.hpp). The flow tells it each battle's start, frames and the end of the series.
class VersusBattleView {
public:
  VersusBattleView() = default;
  VersusBattleView(const VersusBattleView&) = delete;
  VersusBattleView& operator=(const VersusBattleView&) = delete;
  VersusBattleView(VersusBattleView&&) = delete;
  VersusBattleView& operator=(VersusBattleView&&) = delete;
  virtual ~VersusBattleView() = default;

  // A battle of the series starts: the view shows its fighters and readies the battle before its
  // first tick (session::VersusSeries::BattlePrep: the same on both machines).
  virtual void battleStarted(game::battle::Battle& battle) = 0;
  // A battle frame played these ticks, each with its events (none while the other machine is
  // behind, several when it catches up).
  virtual void battleFrame(const game::battle::Battle& battle,
                           std::span<const game::battle::BattleEvents> ticks) = 0;
  // The series is over, failed or left: the battle it showed goes.
  virtual void battlesOver() = 0;

  // The arena the series' battles are on (battle.yaml: versus.arenas; the same on both machines),
  // before the first battle starts.
  virtual void useArena(std::int32_t /*arena*/) {}
  // Whether the view shows something the battle waits for (the fighters' entrance and the banner
  // before the fight, its end after it): the flow holds the battle frames meanwhile, which is
  // lockstep-safe (the other machine waits for this one's inputs) and confirms nothing.
  [[nodiscard]] virtual bool presenting() const { return false; }
  // A battle frame (20 a second) while presenting(); `confirm` was pressed since the last one.
  virtual void presentFrame(bool /*confirm*/) {}
  // The score screen between battles (vs_scene.c: VS_playVersusIntroSequence) is drawn on its own:
  // the arena hides meanwhile. After the `last` battle it shows the series' winner's letters over
  // it, or the drawn series' (`winner` 0 the host, 1 the guest; none a draw).
  virtual void showScore(bool /*shown*/, bool /*last*/, std::optional<std::size_t> /*winner*/) {}
  // A sound of the menus (the system bank's: 2 a move, 3 a pick).
  virtual void menuSound(std::int32_t /*sound*/) {}
  // What the view adds to the versus document's settings.
  virtual void addSettings(screens::ScreenSettings& /*out*/) const {}
};

// What the versus flow needs from the game: the battles, who this machine is, the saves and the
// network. The callbacks let the tests run two flows over a simulated network.
struct VersusFlowDesc {
  // Must outlive the flow and have read the rules (with the ruleset's versus rules).
  const session::BattleAdapter* battles = nullptr;
  game::versus::Identity identity;
  // The saves to pick partners from, read when the player gets to pick.
  std::function<std::vector<VersusSave>()> saves;
  // A link that makes a room, for the host; one that joins the room with its code, for the guest.
  // What goes wrong on the way (no server, a wrong code, no route) is the link's failure.
  std::function<std::unique_ptr<net::PeerLink>()> host;
  std::function<std::unique_ptr<net::PeerLink>(std::string_view code)> join;
  // The seed of a new series, for the host.
  std::function<std::uint64_t()> seed;
  // Whether the series the host starts plays with the boosted techniques (the host's option).
  std::function<bool()> boostedMoves;
  // What shows the battles; none shows only the document. It must outlive the flow.
  VersusBattleView* view = nullptr;
  // Where an arena puts the host's and the guest's fighters (its start: vs_intro.c:
  // VS__placePlayer1, VS__placePlayer2); none keeps them on the rules' arena radius.
  std::function<std::optional<session::VersusPlacement>(std::int32_t arena)> placement;
};

// The screens of an online versus series (apps/docs/modules/apps/game.md, «Online versus»), without
// the UI: a menu to host or join, the host's series length and its room code, the guest's code
// entry, the pick of a save and of its registered partners, the battles with this side's commands,
// the result of each and the series' end, and what went wrong when it ends early.
// It takes the document's actions and the keyboard's text, and gives the settings the document
// shows. Nothing here writes a save.
class VersusFlow {
public:
  enum class View : std::uint8_t {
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

  explicit VersusFlow(VersusFlowDesc desc);
  ~VersusFlow();
  VersusFlow(const VersusFlow&) = delete;
  VersusFlow& operator=(const VersusFlow&) = delete;
  VersusFlow(VersusFlow&&) = delete;
  VersusFlow& operator=(VersusFlow&&) = delete;

  // Starts again at the menu, with no link.
  void open();
  [[nodiscard]] View view() const { return view_; }
  // Once per series that ended with a winner: whether this side won (a drawn series gives none).
  std::optional<bool> takeOutcome() { return std::exchange(outcome_, std::nullopt); }
  // Gives the battles their view once it is built (the screen builds its arena while the players
  // link, not when the menu opens); before a series starts.
  void attachView(VersusBattleView* view) { desc_.view = view; }
  // Whether the player left the versus screens (back to the title).
  [[nodiscard]] bool closed() const { return closed_; }
  // Whether the view takes the keyboard's text (the guest's code entry).
  [[nodiscard]] bool takesText() const { return view_ == View::JoinEntry; }

  // A document action: up, down, left, right, confirm, cancel, or a row's "pick:<n>".
  void act(std::string_view action);
  // The keyboard's text of a frame, and whether Enter was pressed.
  void type(std::string_view text, bool enter);
  // Once per game tick (60 a second): the network, and every third tick a battle frame.
  void tick(net::Millis now);

  [[nodiscard]] screens::ScreenSettings settings() const;
  [[nodiscard]] const session::VersusSeries* series() const {
    return series_ ? &*series_ : nullptr;
  }
  // The room of the last series hosted or joined (nullptr before the first): its phase follows
  // the link, the lineups and the battles, and closes when the series ends or the player leaves.
  [[nodiscard]] const net::RoomSession* room() const { return room_ ? &*room_ : nullptr; }

private:
  void leave();
  void fail(std::string key, std::string detail = {});
  void startHosting();
  void startJoining();
  void enterSavePick();
  void pickPartner();
  void startBattle();
  void takeEvents(const game::battle::BattleEvents& events);
  void actInMatch(std::string_view action);
  void moveCursor(std::int32_t step, std::int32_t count);
  void startScore(game::tournament::VersusScoreShow::Moment moment);
  void tickPresentation();
  [[nodiscard]] std::int32_t arenaOf() const;
  void addHud(screens::ScreenSettings& out) const;
  void addScore(screens::ScreenSettings& out) const;
  [[nodiscard]] bool enoughPartners(const VersusSave& save) const;
  [[nodiscard]] std::int32_t battles() const;
  [[nodiscard]] std::vector<game::battle::Command> localMenu() const;

  VersusFlowDesc desc_;
  View view_ = View::Menu;
  std::optional<bool> outcome_;
  bool closed_ = false;
  std::int32_t cursor_ = 0;
  // The series length the host picks, by its place in the rules' series, and its arena, by its
  // place in the rules' versus arenas.
  std::int32_t seriesChoice_ = 0;
  std::int32_t arenaChoice_ = 0;
  std::string typed_;
  // A code that cannot be one, shown under the entry.
  bool badEntry_ = false;
  std::vector<VersusSave> saves_;
  std::int32_t save_ = 0;
  // The picked partners, by their row in the save's registered partners.
  std::vector<std::int32_t> picks_;
  // The link before the series: the series refers to it, so it goes after it.
  std::unique_ptr<net::PeerLink> link_;
  std::optional<session::VersusSeries> series_;
  // Versus rooms are reached by their code only, so the room sends the directory nothing.
  std::optional<net::RoomSession> room_;
  std::int64_t ticks_ = 0;
  // Battle frames in a row with no tick played: the other machine is behind.
  std::int32_t stalledFrames_ = 0;
  // Frames the result of a battle stays before the next one starts.
  std::int32_t intermissionFrames_ = 0;
  // A first cancel in a battle asks for a second to leave; the frames it waits for it.
  std::int32_t leaveFrames_ = 0;
  // A confirm pressed since the last battle frame, for what the view presents.
  bool confirmed_ = false;
  // The battle frames a battle has shown (vs_hud.c: VS_COMMAND_MENU_BLINK turns every 8).
  std::int64_t shownFrames_ = 0;
  // The score screen on show, with a view: before the first battle, between two and at the end.
  std::optional<game::tournament::VersusScoreShow> score_;
  bool scoring_ = false;
  // The last lines of what happened in the battle: a text key and its names and number.
  struct LogLine {
    std::string key;
    std::string who;
    std::string what;
    std::int32_t amount = 0;
  };
  std::deque<LogLine> log_;
  std::string errorKey_;
  std::string errorDetail_;
};

} // namespace dwe::app
