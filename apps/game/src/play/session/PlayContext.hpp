#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/audio/audio.hpp>
#include <dwe/debug/debug_ui.hpp>
#include <dwe/game/modes/mode_catalog.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/ui/ui.hpp>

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
  // The run began at the Android launcher: the pause menu's quit asks to save and go back to it
  // (game.cpp starts the app again there) instead of closing the app.
  bool returnsToLauncher = false;
};

// The game's mode in the app's catalog; null when the catalog has none of that name (logged).
[[nodiscard]] const game::modes::GameMode* modeOf(const PlayContext& context,
                                                  const session::GameSession& session);

} // namespace dwe::app
