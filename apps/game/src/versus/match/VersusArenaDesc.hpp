#pragma once

#include <AssetsPak.hpp>
#include <Audio.hpp>
#include <DigimonTable.hpp>
#include <GameClock.hpp>
#include <Renderer.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace dwe::app {

struct VersusArenaDesc {
  // All must outlive the arena.
  render::Renderer* renderer = nullptr;
  const assets::VirtualFileSystem* files = nullptr;
  // The species table, for the fighters' sizes; it may be null.
  const assets::DigimonTable* species = nullptr;
  // The sound the techniques and the fighters' clips play through; it may be null (silent).
  audio::Audio* audio = nullptr;
  // The clips its fighters are drawn with (FieldSceneDesc::drawnClips).
  std::shared_ptr<const assets::PakFileSystem> drawnClips = nullptr;
  // The versus' arenas (vs_scene.c: VS_loadArenaAssets(VS_BATTLE_SETUP.stage)), by the series'
  // arena number; the first shows until the series picks one.
  std::vector<session::TournamentAdapter::ArenaStage> arenas;
  // The game clock's rules, for the field the arena stands on.
  ruleset::ClockRules clock;
  // Where the entrance's stats and the time-up box show (the tournament's match document); it may
  // be null.
  ui::Ui* ui = nullptr;
};

// The id the battle holds the rival under (StageFighters::addStageFighter), past any script id.
inline constexpr std::int32_t VersusRivalFighter = 0x1000;

} // namespace dwe::app
