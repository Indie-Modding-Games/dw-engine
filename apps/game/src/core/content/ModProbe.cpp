#include "ModProbe.hpp"

#include <dwe/ruleset/ruleset.hpp>
#include <dwe/ruleset/ruleset_values.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/game_systems.hpp>

#include <algorithm>
#include <format>
#include <string>
#include <utility>

namespace dwe::app {
namespace {

// Whether a file of the ruleset `id` comes from a mod.
bool modTouches(const assets::VirtualFileSystem& files, std::string_view id) {
  const std::string prefix = std::format("{}/{}/", ruleset::RulesFolder, id);
  return std::ranges::any_of(files.ids(), [&](const assets::AssetId& asset) {
    if (!asset.str().starts_with(prefix)) {
      return false;
    }
    return std::ranges::any_of(files.sources(asset), [&](const assets::AssetSource& source) {
      return files.packOf(source).origin == assets::PackOrigin::Mod;
    });
  });
}

core::Result<void> probeNewGame(const assets::VirtualFileSystem& files, std::string_view id) {
  session::GameSystems systems = session::createGameSystems(files);
  auto session = session::GameSession::create({.files = &files,
                                               .rulesetId = std::string{id},
                                               .rules = std::nullopt,
                                               .species = nullptr,
                                               .seed = 1,
                                               .storage = nullptr,
                                               .gameVersion = "probe",
                                               .wallClock = {},
                                               .sound = nullptr,
                                               .systems = std::move(systems.systems)});
  if (!session) {
    return std::unexpected{session.error()};
  }
  return (*session)->startNewGame();
}

} // namespace

std::vector<std::string> rulesetsModsTouch(const assets::VirtualFileSystem& files) {
  std::vector<std::string> ids = ruleset::listRulesets(files);
  std::erase_if(ids, [&](const std::string& id) { return !modTouches(files, id); });
  return ids;
}

std::vector<std::string> rulesetsToProbe(const assets::VirtualFileSystem& files,
                                         std::string_view chosen) {
  std::vector<std::string> ids = rulesetsModsTouch(files);
  if (!std::ranges::contains(ids, chosen)) {
    ids.emplace_back(chosen);
  }
  std::ranges::sort(ids);
  return ids;
}

core::Result<void> probeNewGames(const assets::VirtualFileSystem& files, std::string_view chosen) {
  for (const std::string& id : rulesetsToProbe(files, chosen)) {
    if (auto started = probeNewGame(files, id); !started) {
      return core::fail(std::format("ruleset {}: {}", id, started.error().message));
    }
  }
  return {};
}

} // namespace dwe::app
