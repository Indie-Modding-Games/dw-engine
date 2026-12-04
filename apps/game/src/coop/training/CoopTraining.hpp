#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/coop/training_session.hpp>
#include <dwe/game/weather/climate.hpp>
#include <dwe/session/game_session.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "coop/bridge/CoopGameplayBridge.hpp"
#include "coop/training/CoopTrainingState.hpp"
#include "gym/training/GymScreen.hpp"

namespace dwe::app {

// The first course a player runs in a co-op game says once that the world's time goes on.
inline constexpr std::string_view CoopTrainingClockText = "online.coop.training_clock";
inline constexpr std::string_view CoopSleepWaitText = "online.coop.sleep_wait";
// Robust sessions (#460): the partner is too far ahead of the world, the machine is full, the host
// did not answer, and the partner lived its hour ahead of the world.
inline constexpr std::string_view CoopTrainingExhaustedText = "online.coop.training_exhausted";
inline constexpr std::string_view CoopTrainingFullText = "online.coop.training_full";
inline constexpr std::string_view CoopTrainingNoAnswerText = "online.coop.training_no_answer";
inline constexpr std::string_view CoopTrainingLeadText = "online.coop.training_lead";
inline constexpr std::string_view CoopLeadHoursText = "online.coop.lead_hours";
inline constexpr std::string_view CoopLeadMinutesText = "online.coop.lead_minutes";

// One guest the host tells the clock and the trainings to.
struct CoopTrainingPeer {
  game::coop::PlayerId id = game::coop::GuestPlayerId;
  CoopGameplayBridge* bridge = nullptr;
};

// Training in a shared world (#365, apps/docs/architecture/coop-training.md), an engine addition.
// The host tells every guest its clock, the world's, about once a second and at once when it stops,
// starts or jumps; a guest's session follows it (session::ClockShare::Guest). Every course goes
// through the host's session table (#460, "Robust sessions"): this player's game asks for it,
// reports its phases and hears the table; the tags and the busy rules read only that table. The
// clock carries the host's weather roll (#455), told again at once when it changes; a guest's
// field rolls it.
class CoopTraining final : public GymGate {
public:
  // The host's tick, after the game's: the clock to each guest that needs it, their asks and
  // phases in, the answers and the table out, the watchdogs, and the world's jump when everyone is
  // busy. `ownCourse` is the host's own (PlaySession::trainingCourse).
  void hostTick(session::GameSession& session, std::string_view ownCourse,
                std::span<const CoopTrainingPeer> guests, double realSeconds, bool asleep);
  // A guest's tick: the host's clock into its session, the answers and the table in, its own asks
  // and phases out.
  void guestTick(session::GameSession& session, std::string_view ownCourse,
                 game::coop::PlayerId self, CoopGameplayBridge& host, double realSeconds,
                 bool asleep);

  // The host's weather roll, told with its clock (FieldWeather::weatherRoll).
  void shareWeather(game::weather::WeatherRoll roll) { weather_.weather = roll; }
  // A guest's side: the host's roll once heard.
  [[nodiscard]] std::optional<game::weather::WeatherRoll> hostWeather() const {
    return weather_.heard;
  }

  // Whether that player's partner is on a course now, as the host's table says.
  [[nodiscard]] bool training(game::coop::PlayerId id) const;
  [[nodiscard]] const game::coop::TrainingTable& table() const;
  // True once a co-op game, as this player's first course starts.
  [[nodiscard]] bool takeClockNotice();
  // A refusal or the partner's lead, once.
  [[nodiscard]] std::optional<CoopTrainingNotice> takeNotice();

  // A guest left: its training ends, and it hears everything again if it comes back.
  void playerLeft(game::coop::PlayerId id);
  // The game ended.
  void reset();

  void want(std::string_view course) override;
  [[nodiscard]] Answer answer() override;
  [[nodiscard]] std::uint8_t spot() const override { return state_.client.spot(); }
  void phase(game::coop::TrainingPhase phase) override;
  [[nodiscard]] bool takeAbort() override { return state_.client.takeAbort(); }

private:
  CoopTrainingState state_;
  CoopWeatherShare weather_;
};

} // namespace dwe::app
