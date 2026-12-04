#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// The rulesets a mod adds or changes (any of their files comes from a mod), sorted.
[[nodiscard]] std::vector<std::string> rulesetsModsTouch(const assets::VirtualFileSystem& files);

// The rulesets a game on these packs may start with: the chosen one and every ruleset a mod adds
// or changes, sorted and without repeats.
[[nodiscard]] std::vector<std::string> rulesetsToProbe(const assets::VirtualFileSystem& files,
                                                       std::string_view chosen);

// Whether a game starts on a stack with mods (the content's mods' check, D11): for each ruleset of
// rulesetsToProbe, the session loads its tables and a new game begins, without saving. The error
// names the ruleset.
core::Result<void> probeNewGames(const assets::VirtualFileSystem& files, std::string_view chosen);

} // namespace dwe::app
