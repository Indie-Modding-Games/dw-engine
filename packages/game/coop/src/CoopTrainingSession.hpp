#pragma once

#include <CoopProtocol.hpp>
#include <CoopTrainingBoard.hpp>
#include <CoopTrainingGate.hpp>
#include <CoopTrainingWord.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Robust co-op training sessions (#460, apps/docs/architecture/coop-training.md "Robust sessions"):
// the host owns one state machine per player, grants the machine spots, watches every phase's bound
// and tells everyone the table. Each player's game, the host's own included, asks for a course and
// reports its phases through a TrainingClient.
namespace dwe::game::coop {

// The partner's lead over the world's clock may reach this many minutes; a course that would pass
// it is refused until the world catches up.
inline constexpr std::int32_t TrainingLeadCapMinutes = 180;
// A course charges its partner this many minutes of its own time.
inline constexpr std::int32_t TrainingCourseMinutes = 60;

// How long each phase may last on the host before its watchdog releases it, in real seconds.
struct TrainingBounds {
  double granted = 10.0;
  double running = 150.0;
  double awarding = 30.0;
  double releasing = 10.0;
  // A player's game waits this long for the host's answer before it gives up the ask.
  double requested = 6.0;
  // A client sends its ask or its phase again this often until the host's table shows it.
  double resend = 0.5;
  // Spots per machine: its own and the side spots beside it.
  std::uint8_t spots = static_cast<std::uint8_t>(MaxPlayers);
};

[[nodiscard]] std::optional<double> phaseBound(const TrainingBounds& bounds, TrainingPhase phase);
[[nodiscard]] bool activePhase(TrainingPhase phase);
// Whether a player in that phase is busy for trades and battles.
[[nodiscard]] bool busyPhase(TrainingPhase phase);

// The minutes left before a partner with `leadMinutes` may train again; 0 when it may now.
[[nodiscard]] std::int32_t leadWaitMinutes(std::int32_t leadMinutes);

// What the host's watchdog or an interruption ended, for the log and the tests.
struct TrainingRelease {
  PlayerId player = HostPlayerId;
  std::uint32_t session = 0;
  TrainingPhase phase = TrainingPhase::Idle;
  TrainingEnd end = TrainingEnd::Released;
};

// The host's side: the table, the spots and the watchdogs.
class TrainingHost : private TrainingBoard {
public:
  explicit TrainingHost(TrainingBounds bounds = {});

  // A player's ask (the host's own too). The answer to send back; none for a stale or repeated one
  // that needs nothing.
  [[nodiscard]] std::optional<TrainingAnswer> ask(PlayerId from, const TrainingAsk& ask,
                                                  double now);
  // A player's phase, lead and sleep; the link's player, whatever the message names.
  void report(PlayerId from, const TrainingReport& report, double now);
  // Expired phases end; what ended.
  [[nodiscard]] std::vector<TrainingRelease> tick(double now);

  void join(PlayerId player);
  // A player left or lost its link: its session ends.
  std::optional<TrainingRelease> leave(PlayerId player);
  // Its game can no longer run the course (a map change, a battle, an evolution, death).
  std::optional<TrainingRelease> interrupt(PlayerId player, TrainingEnd end);

  // When every connected player is busy (on a course, in its award or asleep) at the moment a
  // session ended, the world's clock jumps by the smallest lead among them, as one session alone
  // would. Taken once per ending; the host moves its clock by it and the leads shrink.
  [[nodiscard]] std::int32_t takeWorldJumpMinutes();
  // The host's clock jumped `minutes`: every lead it knows shrinks by that until the next report.
  void worldJumped(std::int32_t minutes);

  using TrainingBoard::seat;
  using TrainingBoard::table;
  [[nodiscard]] bool connected(PlayerId player) const;
  using TrainingBoard::takeChanged;

  // The invariants of the design (no spot held twice, every active seat with a course and within
  // its bound, Idle seats hold nothing, no lead past the cap). Empty when they hold.
  [[nodiscard]] std::string broken(double now) const;

private:
  struct Watch {
    double since = 0.0;
    std::uint32_t lastSession = 0;
    std::optional<TrainingAnswer> answer;
  };

  [[nodiscard]] std::optional<std::uint8_t> freeSpot(std::string_view course) const;
  void enter(PlayerId player, TrainingPhase phase, double now);
  TrainingRelease release(PlayerId player, TrainingEnd end);

  TrainingBounds bounds_;
  std::array<Watch, MaxPlayers> watch_{};
  std::array<bool, MaxPlayers> connected_{true, false, false, false};
  bool endingDue_ = false;
  PlayerId ender_ = HostPlayerId;
};

// A player's side, the host's own player included: it asks, waits for the answer, follows its
// game's phases and hears the host's table.
class TrainingClient : private TrainingGate, private TrainingWord {
public:
  using Gate = TrainingGate::Gate;

  explicit TrainingClient(PlayerId self, TrainingBounds bounds = {});

  // The player's game wants to start `course` with its partner `leadMinutes` ahead of the world.
  // Refused at once, without asking, when the lead is too far ahead.
  void want(std::string_view course, std::int32_t leadMinutes, double now);
  using TrainingGate::gate;
  using TrainingGate::refusal;
  using TrainingGate::spot;
  using TrainingGate::taken;
  using TrainingGate::waitMinutes;

  // The game's course moved on: Running, Awarding, Releasing, then Idle once its partner is back.
  void phase(TrainingPhase phase, double now);
  using TrainingWord::setAsleep;
  using TrainingWord::setLead;

  void hear(const TrainingAnswer& answer, double now);
  void hear(const TrainingTable& table);
  // The host ended this player's running session (its watchdog, an interruption): the game
  // releases its course. True once.
  [[nodiscard]] bool takeAbort();

  // What to send the host now (the first time and again every `resend` until the table shows it).
  [[nodiscard]] std::vector<Message> outbox(double now);
  // The ask got no answer in time.
  void tick(double now);

  using TrainingWord::lead;
  using TrainingWord::phase;
  using TrainingWord::session;
  [[nodiscard]] const TrainingTable& table() const { return table_; }
  // A link lost or a new game: everything starts again; the session count goes on.
  void reset();

private:
  // The ask ends without a course: refused (why, minutes to wait) and back to Idle.
  void giveUp(TrainingRefusal refusal, std::int32_t waitMinutes);

  TrainingBounds bounds_;
  std::string course_;
  bool aborted_ = false;
  double askedAt_ = 0.0;
  TrainingTable table_;
};

} // namespace dwe::game::coop
