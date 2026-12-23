#pragma once

#include <Ruleset.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace dwe::app {

// Where the game reads its packs and keeps its files, and the rules it plays by.
struct ContentOptions {
  // The content folder: its packs, those in its packs/ folder, and the team's packs (a package's or
  // the source tree's) when it has no game pack of its own. Without --content, main picks
  // content::defaultContentFolder: ./content when it has a base pack, else the one the first start
  // installs in the user's data folder.
  std::filesystem::path content = "content";
  // Whether --content (or --check-content) named it: a folder the player did not choose never asks
  // for the disc.
  bool contentGiven = false;
  // Folders with more packs, such as mods (--mods, may repeat). The VFS stacks them by layer and
  // priority.
  std::vector<std::filesystem::path> mods;
  // The folder of the installed species (--species, the launcher's <data>/species): each one mounts
  // as a mod.
  std::filesystem::path species;
  // The file the game keeps its load report in (--load-report, the launcher's
  // <data>/load_report.yaml): what it left out or replaced while loading, and why (D11).
  std::filesystem::path loadReport;
  // Set by --dev-assets: also use the local assets of the dev assets config, with a banner on
  // screen (apps/docs/architecture/development-assets.md). Never on by default.
  bool devAssets = false;
  // The ruleset the game plays with (--ruleset <id>): rules/<id>/ in the packs.
  std::string ruleset{dwe::ruleset::OriginalRuleset};
  // --battle classic|folder, over the mode's or the save's system; nullopt: theirs.
  std::optional<std::string> battle;
  // The story lock's stage to play (--story-stage <id>|all) instead of the ruleset's active_stage;
  // "all" opens everything, for development and tests. Empty: the ruleset's.
  std::string storyStage;
  // The folder of the save files (--saves); the user's data folder when not given.
  std::optional<std::filesystem::path> saves;
  // A loaded game sees only the mods its save was written with (--save-packs).
  bool savePacks = false;
  // Where the bug reports (F12) go (--reports); `reports` in the user's data folder when not given.
  std::optional<std::filesystem::path> reports;
};

} // namespace dwe::app
