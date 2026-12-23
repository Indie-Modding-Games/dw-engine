#pragma once

#include <Audio.hpp>
#include <CoreError.hpp>
#include <GameSession.hpp>
#include <GameSystems.hpp>
#include <LoadReport.hpp>
#include <SaveSlots.hpp>
#include <SaveStorage.hpp>
#include <VirtualFileSystem.hpp>

#include <memory>
#include <optional>

#include "app_flow.hpp"
#include "options.hpp"

namespace dwe::app {

// The game the app plays and the folder it saves to.
struct GameStart {
  // Nothing when the game is not saved: an autotest without --saves, or no user data folder.
  std::unique_ptr<game::save::DiskSaveStorage> storage;
  std::unique_ptr<session::GameSession> session;
  // The session's adapters by type, for the battle and the partner's menus; the session owns them.
  session::GameSystems systems;
};

// The folder the game saves to, or nothing when it is not saved. `keepsSaves` is false for an
// autotest, which writes no save unless --saves names a folder.
std::unique_ptr<game::save::DiskSaveStorage> saveStorageFor(const Options& options,
                                                            bool keepsSaves);

// The packs a save plays with (--save-packs), without the mods it was written without; nothing when
// that is every mounted pack, or without a save.
std::shared_ptr<const assets::VirtualFileSystem> saveContent(const assets::VirtualFileSystem& files,
                                                             const Options& options,
                                                             bool keepsSaves,
                                                             const PlayStart& play);

// Starts the game `play` asks for with the command line's --clock-speed, --ruleset and --seed on
// the packs, which must outlive it, as must `sound` (nullptr: a silent game).
core::Result<GameStart> startGame(const assets::VirtualFileSystem& files, const Options& options,
                                  bool keepsSaves, const PlayStart& play, audio::Audio* sound);

// What a loaded save names that no pack has (D11): a partner whose species is not installed plays
// as the last installed form of its line, and a removed mod's items wait outside the bag. The load
// report says so.
void reportSaveFallbacks(const GameStart& game, modules::LoadReport& report);

} // namespace dwe::app
