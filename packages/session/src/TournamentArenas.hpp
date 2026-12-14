#pragma once

#include <BattleRequests.hpp>
#include <BracketAnimation.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <MapDocument.hpp>
#include <Ruleset.hpp>
#include <Tournament.hpp>
#include <TournamentCupExtras.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

// The arena of a cup entered on this map (STD_initializeTournament, STD_loadArenaAssets): its
// model, its collision grid, where the fighters stand and its camera.
struct TournamentArenaStage {
  std::string model;
  assets::MapCollision collision;
  game::tournament::ArenaStart start;
  // How far each fighter runs in during the intro, to its start (STD_runIntro).
  std::int32_t walkIn = 0;
  std::int32_t partnerYaw = 0;
  std::int32_t rivalYaw = 0;
  game::tournament::ArenaCamera camera;
  // The arena's song font and its songs (STD_MUSIC); none when the rules give none.
  std::optional<std::int32_t> musicFont;
  std::optional<game::tournament::ArenaMusic> music;
};

// The arenas the cups are fought on and the bracket the cup shows before each match (data/stadium's
// tables and tournament.yaml's bracket).
class TournamentArenas {
public:
  explicit TournamentArenas(const assets::VirtualFileSystem* files) : files_(files) {}

  // The arenas of the tournament section; kept as they were when it has none.
  core::Result<void> readArenas(const ruleset::Section& section);
  // The bracket's tables of data/stadium with the bracket rules; none for an extraction made
  // before dwx read them or a ruleset without the rules.
  void readBoard(const core::YamlNode& stadium,
                 std::optional<game::tournament::BracketRules> rules);
  void clearBoard();

  // `model`, when given, picks the rules' arena with that model (a pack's cup's `arena`); an
  // unknown or empty one leaves the map's.
  core::Result<TournamentArenaStage> arenaStage(std::string_view map,
                                                std::string_view model = {}) const;
  // The arena by its id in the rules (STD_ARENA_MODELS), as the versus picks it
  // (vs_scene.c: VS_loadArenaAssets(VS_BATTLE_SETUP.stage)); it fails past the last one.
  core::Result<TournamentArenaStage> arenaStageAt(std::size_t index) const;
  // The songs of a match fought on the arena of `map`, when the rules give them.
  [[nodiscard]] std::optional<MatchMusic> matchMusicOf(std::string_view map,
                                                       std::string_view model = {}) const;

  // nullptr for an extraction or a ruleset without them.
  [[nodiscard]] const game::tournament::BracketLayout* bracketLayout() const {
    return bracketLayout_ ? &*bracketLayout_ : nullptr;
  }
  [[nodiscard]] const game::tournament::BracketRules* bracketRules() const {
    return bracketRules_ ? &*bracketRules_ : nullptr;
  }
  // A cup's grade card (STD_GRADES); empty when unknown.
  [[nodiscard]] std::string cardImage(std::int32_t cup) const;

private:
  // The arena of a cup on `map`: the one its data/maps entry names, or the rules'.
  [[nodiscard]] std::size_t arenaOf(std::string_view map) const;
  [[nodiscard]] std::size_t arenaIndex(std::string_view map, std::string_view model) const;

  const assets::VirtualFileSystem* files_;
  std::optional<game::tournament::ArenaRules> arena_;
  std::optional<game::tournament::BracketLayout> bracketLayout_;
  std::optional<game::tournament::BracketRules> bracketRules_;
  std::vector<std::string> stadiumGrades_;
};

} // namespace dwe::session
