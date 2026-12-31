#pragma once

#include <AssetsPak.hpp>
#include <Audio.hpp>
#include <DebugUi.hpp>
#include <ModeCatalog.hpp>
#include <Renderer.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <filesystem>
#include <memory>
#include <optional>

#include "Composition.hpp"
#include "core/settings/UserSettings.hpp"
#include "options.hpp"

namespace dwe::render {
class UpscaleCache;
}
namespace dwe::rhi {
class Device;
}
namespace dwe::session {
class GameSession;
}

namespace dwe::app {

// What every game uses of the app; all of it outlives the games.
struct PlayContext {
  const Options* options = nullptr;
  // False for an autotest, which writes no save unless --saves names a folder.
  bool keepsSaves = true;
  const assets::VirtualFileSystem* files = nullptr;
  // What one save plays with, when that is not every mounted pack: `files` then points into it, and
  // the game keeps it.
  std::shared_ptr<const assets::VirtualFileSystem> saveFiles = nullptr;
  rhi::Device* device = nullptr;
  render::Renderer* renderer = nullptr;
  ui::Ui* ui = nullptr;
  // Where the game's sounds play; nullptr plays none.
  audio::Audio* sound = nullptr;
  debug::DebugUi* debugUi = nullptr;
  UserSettings* userSettings = nullptr;
  // Where the player's settings are saved; nothing for runs that must not touch them (autotests).
  std::optional<std::filesystem::path> settingsFile;
  const game::modes::ModeCatalog* modes = nullptr;
  // The app's composition root; the game starts its own features there and stops them when it ends.
  Composition* composition = nullptr;
  // Where HD scenery's upscaler keeps what it made; nothing keeps nothing.
  std::shared_ptr<const render::UpscaleCache> upscaleCache = nullptr;
  // The clips smooth motion draws the species with (FieldSceneDesc::drawnClips).
  std::shared_ptr<const assets::PakFileSystem> drawnClips = nullptr;
  // The run began at the Android launcher: the pause menu's quit asks to save and go back to it
  // (game.cpp starts the app again there) instead of closing the app.
  bool returnsToLauncher = false;
};

} // namespace dwe::app
