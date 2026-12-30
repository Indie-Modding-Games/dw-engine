#pragma once

#include <FieldFeature.hpp>

#include <memory>

#include "OwnOptions.hpp"
#include "mode_options.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayContext.hpp"
#include "session_start.hpp"

namespace dwe::app {

// What the rest of the game is built on: the app services it was given, the game's session and
// systems, the field and the ruleset's species and mode options. The app's PlayContext only hands
// them over: no part looks a service up in it.
struct PlayCore {
  PlayCore(const PlayContext& services, GameStart started, std::unique_ptr<FieldFeature> field);

  const Options& options;
  std::shared_ptr<const assets::VirtualFileSystem> saveFiles;
  const assets::VirtualFileSystem& files;
  rhi::Device& device;
  ui::Ui& ui;
  audio::Audio* sound;
  debug::DebugUi& debugUi;
  UserSettings& userSettings;
  std::optional<std::filesystem::path> settingsFile;
  const game::modes::ModeCatalog* modes;
  bool returnsToLauncher;
  GameStart game;
  std::unique_ptr<FieldFeature> scene;
  RulesetSpecies species;
  OwnOptions ownOptions;
  ModeOptions modeOptions;
  Composition& composition;
};

} // namespace dwe::app
