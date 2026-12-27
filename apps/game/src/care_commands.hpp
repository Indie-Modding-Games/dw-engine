#pragma once

#include <CoreError.hpp>
#include <GameSession.hpp>
#include <ScriptVm.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {
class PoopCareAdapter;
}

namespace dwe::app {

// The console's and the scripts' debug commands for the partner's care, until the field's toilets
// and beds, the training screens and the clock options exist (phase 4). Each one calls the
// session's command as the player's would and adds no rule of its own; the autotest routes play the
// raising loop with them.
inline constexpr std::string_view ToiletCommand = "toilet"; // toilet(""): useToilet
inline constexpr std::string_view SleepCommand = "sleep";   // sleep(""): sleep, if the partner can
inline constexpr std::string_view TrainCommand = "train"; // train("<place> <course>"): one session
inline constexpr std::string_view ScoldDebugCommand =
    "scold"; // scold(""): scold, as the care tab's Scold
inline constexpr std::string_view ClockSpeedCommand =
    "clock_speed"; // clock_speed("<multiplier>"): setSpeed
inline constexpr std::string_view CarerPointsCommand =
    "carer_points"; // carer_points("<points>"): the carer score, its levels and prizes
inline constexpr std::string_view DateCommand =
    "date"; // date("days <n>"): moves the calendar (SessionDateJump.hpp)
inline constexpr std::string_view HealCommand = "heal"; // heal(""): full HP and MP

// Queues the care commands the console and the scripts send, and runs them between frames, like the
// menus' commands.
class CareCommands {
public:
  // Binds the commands to the script VM; the commands stay valid while this object lives.
  void bind(script::ScriptVm& scripts);

  // Runs the queued commands on the session, in order; a command that fails is logged and the rest
  // still run. Whether any ran. `scoldScene` plays a scold in the field; without it, or when it
  // says false, the scold counts at once.
  bool apply(session::GameSession& session, session::PoopCareAdapter* carer,
             const std::function<bool()>& scoldScene = {});

  // Whether a command is queued.
  [[nodiscard]] bool pending() const { return !queued_.empty(); }

private:
  enum class Kind : std::uint8_t {
    Toilet,
    Sleep,
    Train,
    Scold,
    ClockSpeed,
    CarerPoints,
    Date,
    Heal
  };
  struct Queued {
    Kind kind = Kind::Toilet;
    std::string argument;
  };

  static core::Result<void> run(session::GameSession& session, session::PoopCareAdapter* carer,
                                const Queued& command);
  static core::Result<void> addCarerPoints(session::GameSession& session,
                                           session::PoopCareAdapter* carer,
                                           std::string_view argument);
  static core::Result<void> train(session::GameSession& session, std::string_view argument);
  static core::Result<void> setClockSpeed(session::GameSession& session, std::string_view argument);
  static core::Result<void> changeDate(session::GameSession& session, std::string_view argument);
  static void heal(session::GameSession& session);

  std::vector<Queued> queued_;
};

} // namespace dwe::app
