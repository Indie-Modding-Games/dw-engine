#pragma once

#include <dwe/ruleset/game_clock.hpp>
#include <dwe/session/session_music.hpp>
#include <dwe/session/session_sound.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "battle_scene_view.hpp"
#include "field/FieldFeature.hpp"
#include "tournament_match_screen.hpp"
#include "versus/match/VersusArenaDesc.hpp"

namespace dwe::app {

// What the arena stands on: its field, its sound and the arena and species it draws.
struct VersusArenaWorld {
  VersusArenaDesc desc;
  // The game clock the field stands in, before the field that reads it.
  std::unique_ptr<ruleset::GameClock> clock;
  std::unique_ptr<FieldFeature> scene;
  std::optional<session::SessionSound> sound;
  std::optional<session::SessionMusic> music;
  std::optional<TournamentMatchScreen> matchScreen;
  std::size_t arenaIndex = 0;
  // The arenas preloadArena went through.
  std::size_t preloaded = 0;
  ShotColumns shotColumns;
  // The fighter k > 0 is the stage fighter enemyNpcs[k - 1].
  std::vector<std::int32_t> enemyNpcs{VersusRivalFighter};
  // The species drawn: the partner's and the rival's.
  std::array<std::string, 2> drawn;
};

} // namespace dwe::app
