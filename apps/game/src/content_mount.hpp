#pragma once

#include <LoadReport.hpp>
#include <dwe/content/game_content.hpp>
#include <dwe/core/error.hpp>

#include <memory>

#include "options.hpp"

namespace dwe::app {

// Mounts the game's content: the packs of --content and --mods and, with --dev-assets, the dev
// assets named by the config of the current folder or, failing that, of the user's data folder,
// with its disc image read through dwx (content::openDevAssets,
// apps/docs/architecture/development-assets.md). With UI addons, also the ones the player copied
// into the user data folder's ui/addons/ (apps/docs/modding/ui-addons.md).
core::Result<std::unique_ptr<content::GameContent>> mountGameContent(const Options& options,
                                                                     bool withUiAddons = false);

// The game's mount (D11): a mod with which a new game does not start on the chosen ruleset, or on
// one the mods add or change (probeNewGames), is left out like one that does not mount. The report
// gets what the mount left out (reportMount) and, from then on, keeps --load-report written.
core::Result<std::unique_ptr<content::GameContent>>
mountGameContent(const Options& options, bool withUiAddons, modules::LoadReport& report);

} // namespace dwe::app
