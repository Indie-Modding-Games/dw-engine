#pragma once

#include <PartnerState.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {

// Batch training, an engine improvement (apps/docs/modules/apps/game.md, «Gym sessions»): a
// course the story starts at a gym runs this many sessions in a row instead of one. Each session is
// the original's (its gains, the hour it costs, the tiredness and what the partner does after it),
// only without asking again; 1 is the original. A UI setting and the pause menu's command with the
// same name.
inline constexpr std::string_view GymSessionsSetting = "gym_sessions";
inline constexpr int GymSessionsMin = 1;
inline constexpr int GymSessionsMax = 5;
// How far the player may walk from where a session left it before the batch stops (world units,
// five collision cells): room to feed the partner or clean a pile beside the machine, not to go
// elsewhere on the map.
inline constexpr float GymBatchLeash = 500.0F;
// The question about the partner's needs waits for a notice that would cover it to go: a moment
// once the field is free, for the notices that come up then, and never past the longest wait, so a
// chain of notices cannot hold it back (one stays up 3.5 s).
inline constexpr double GymBatchSettleSeconds = 0.25;
inline constexpr double GymBatchNoticeSeconds = 5.0;

// What the field is doing when the next session of a batch could start.
struct GymBatchMoment {
  // Nothing holds the field: no course, no stats box, no script or text, no menu, no battle and no
  // scene of the partner's (the pile, the toilet, eating, praise, sleep, evolution, death).
  bool fieldIdle = false;
  // The needs and states the partner shows.
  game::partner::Conditions conditions;
  // The map the player is on: leaving the gym's map stops the batch.
  std::string_view map;
  // Where the player stands on the ground (x, z).
  glm::vec2 player{};
  // A notice is up at the top of the screen, where the batch's question shows.
  bool noticeShown = false;
  // The time since the last moment.
  double seconds = 0.0;
};

// Why a batch stopped before its last session.
enum class GymBatchStop : std::uint8_t {
  None,
  Cancelled,
  MapChanged,
  PartnerUnfit,
  WalkedAway,
  PartnerFirst
};

// The needs a batch asks the player about (hungry, the toilet, sleepy) and the states that end it
// (tired, sulking, injured, sick), out of what the partner shows.
[[nodiscard]] game::partner::Conditions gymBatchNeeds(const game::partner::Conditions& shown);
[[nodiscard]] game::partner::Conditions gymBatchUnfit(const game::partner::Conditions& shown);

// The sessions a batch started so far, and those it was asked for.
struct GymBatchCount {
  int done = 0;
  int total = 0;
};

class GymBatch {
public:
  // The sessions a course runs in a row, from the option; clamped to GymSessionsMin..Max. It counts
  // from the next course the story starts.
  void setSessions(int sessions);
  [[nodiscard]] int sessions() const { return sessions_; }

  // The story started `course` on `map` (call_routine 7): its first session runs now.
  void begin(std::string_view course, std::string_view map);
  // The player ended a session early: the batch ends with it.
  void cancel() { stop(GymBatchStop::Cancelled); }
  // The course to start now, if the batch has one and the field allows it; nothing while the field
  // is busy or a question waits, and nothing ever again once the batch stopped. The first
  // moment after a session marks where the player stands; walking farther than GymBatchLeash from
  // there stops the batch.
  [[nodiscard]] std::optional<std::string> next(const GymBatchMoment& moment);
  // The sessions still to run after the current one.
  [[nodiscard]] int left() const { return left_; }
  // The needs the batch asks the player about before its next session; none when it does not ask.
  [[nodiscard]] const game::partner::Conditions& asks() const { return question_.asks; }
  // The player's answer: train on, and those needs are not asked about again in this batch, or see
  // to the partner first, which ends the batch.
  void answer(bool trainOn);
  [[nodiscard]] const GymBatchCount& count() const { return count_; }
  // Why the batch stopped early, or None.
  [[nodiscard]] GymBatchStop stopped() const { return stopped_; }

private:
  // What the player is asked about the partner's needs.
  struct Question {
    game::partner::Conditions asks;
    // The needs the player trains on with.
    game::partner::Conditions allowed;
    // How long the question has had a free field.
    double waited = 0.0;
  };

  void stop(GymBatchStop why);

  int sessions_ = GymSessionsMin;
  GymBatchCount count_;
  int left_ = 0;
  std::string course_;
  std::string map_;
  std::optional<glm::vec2> anchor_;
  Question question_;
  GymBatchStop stopped_ = GymBatchStop::None;
};

} // namespace dwe::app
