#pragma once

#include <AssetsPak.hpp>
#include <Audio.hpp>
#include <Renderer.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <memory>
#include <optional>
#include <vector>

#include "options.hpp"
#include "versus/match/VersusArena.hpp"
#include "versus/match/VersusFlow.hpp"
#include "versus/match/VersusLoopback.hpp"

namespace dwe::ruleset {
class Ruleset;
} // namespace dwe::ruleset

namespace dwe::session {
class BattleAdapter;
struct VersusPlacement;
} // namespace dwe::session

namespace dwe::app {

// What VersusScreen is given: the renderer and the audio, which must outlive it, may be null.
struct VersusScreenDesc {
  const assets::VirtualFileSystem* files = nullptr;
  const Options* options = nullptr;
  bool keepsSaves = false;
  ui::Ui* ui = nullptr;
  render::Renderer* renderer = nullptr;
  audio::Audio* audio = nullptr;
  std::shared_ptr<const assets::PakFileSystem> drawnClips = nullptr;
};

// What VersusScreen keeps (VersusScreen.cpp).
struct VersusScreenState {
  VersusScreenDesc desc;
  bool smoothMotion = true;
  bool relayOnly = false;
  bool boostedMoves = true;
  std::unique_ptr<ruleset::Ruleset> rules;
  std::unique_ptr<session::BattleAdapter> battles;
  // Where each arena's battles start (vs_intro.c: VS__placePlayer1), once the arena is built.
  std::vector<session::VersusPlacement> placements;
  bool arenaBuilt = false;
  // Whether the last tick's view was one where the players link, and the arena models are left to
  // load ahead.
  bool linking = false;
  bool preloading = true;
  // The arena the battles show on, and the other player's view of --versus-loopback, which readies
  // its battles as this machine's are; both before the flows that call them.
  std::unique_ptr<VersusArena> arena;
  std::unique_ptr<VersusBattleView> rivalView;
  // With --versus-loopback: the other player's flow desc (the links aside) and the other player of
  // this opening, before the flow, whose links borrow its network.
  std::optional<VersusFlowDesc> rivalDesc;
  std::unique_ptr<VersusLoopback> loopback;
  std::optional<VersusFlow> flow;
  std::optional<bool> outcome;
  // The last tick's time, for the loopback's clock.
  std::optional<double> lastSeconds;
  bool active = false;
  bool closed = false;
};

} // namespace dwe::app
