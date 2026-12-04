#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/coop/training_session.hpp>
#include <dwe/game/weather/climate.hpp>
#include <dwe/session/shared_clock.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <string>

#include "coop/hud/CoopHud.hpp"

namespace dwe::app {

// A notice of the training for this player's HUD: its text key and what {name} stands for.
struct CoopTrainingNotice {
  std::string text;
  CoopPeerLabel label;
};

// The host's weather roll told with its clock, and on a guest the host's roll once heard; a game's
// end keeps them.
struct CoopWeatherShare {
  game::weather::WeatherRoll weather;
  std::optional<game::weather::WeatherRoll> told;
  std::optional<game::weather::WeatherRoll> heard;
};

// What CoopTraining keeps for one co-op game (CoopTraining.cpp).
struct CoopTrainingState {
  session::WorldClockTeller teller;
  std::set<game::coop::PlayerId> clockTold;
  // Each player's course, empty when it does not train.
  std::array<std::string, game::coop::MaxPlayers> courses{};
  // The host's side: what it told each guest of each player's course.
  std::array<std::array<std::string, game::coop::MaxPlayers>, game::coop::MaxPlayers> told{};
  // A guest's side: its own course as it last told the host.
  std::string sent;
  bool sentOnce = false;
  bool noticeShown = false;
  bool noticeDue = false;

  game::coop::TrainingHost host{};
  game::coop::PlayerId self = game::coop::HostPlayerId;
  game::coop::TrainingClient client{game::coop::HostPlayerId};
  std::set<game::coop::PlayerId> tableTold;
  double now = 0.0;
  double tableSince = 0.0;
  bool isHost = true;
  std::int32_t lead = 0;
  std::int32_t leadShown = 0;
  bool awardSeen = false;
  std::optional<CoopTrainingNotice> notice;
};

} // namespace dwe::app
