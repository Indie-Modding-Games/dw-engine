#include <AssetId.hpp>
#include <AssetsReadById.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <ModeCatalog.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "messages.hpp"

namespace dwe::game::modes {

namespace {

constexpr std::string_view ModesFolder = "modes/";
constexpr std::string_view ManifestName = "/mode";

// The folder of a mode's manifest id (modes/<folder>/mode), or nothing for another asset.
std::optional<std::string_view> modeFolder(std::string_view id) {
  if (!id.starts_with(ModesFolder) || !id.ends_with(ManifestName)) {
    return std::nullopt;
  }
  const std::string_view folder =
      id.substr(ModesFolder.size(), id.size() - ModesFolder.size() - ManifestName.size());
  if (folder.empty() || folder.contains('/')) {
    return std::nullopt;
  }
  return folder;
}

bool hasRuleset(const assets::VirtualFileSystem& files, std::string_view ruleset) {
  const auto id = assets::AssetId::parse(std::format("rules/{}/ruleset", ruleset));
  return id && files.resolve(*id) != nullptr;
}

core::Result<GameMode> readMode(const assets::VirtualFileSystem& files, const assets::AssetId& id,
                                std::string_view folder) {
  auto text = assets::readDocumentText(files, id.str());
  if (!text) {
    return std::unexpected{text.error()};
  }
  auto mode = parseGameMode(*text, folder);
  if (!mode) {
    return core::fail(std::format("{}: {}", id.str(), mode.error().message));
  }
  for (const std::string& ruleset : mode->rulesets) {
    if (!hasRuleset(files, ruleset)) {
      return core::fail(core::formatMessage(messages::ModeNoRuleset, mode->id, ruleset));
    }
  }
  return mode;
}

} // namespace

ModeCatalog ModeCatalog::load(const assets::VirtualFileSystem& files) {
  std::vector<GameMode> modes;
  std::vector<SkippedMode> skipped;
  for (const assets::AssetId& id : files.ids()) {
    const auto folder = modeFolder(id.str());
    if (!folder) {
      continue;
    }
    if (auto mode = readMode(files, id, *folder)) {
      modes.push_back(std::move(*mode));
    } else {
      core::logError("{}",
                     core::formatMessage(messages::ModeSkipped, *folder, mode.error().message));
      skipped.push_back({.id = std::string{*folder}, .reason = mode.error().message});
    }
  }
  ModeCatalog catalog{std::move(modes), std::move(skipped)};
  std::string names;
  for (const GameMode& mode : catalog.modes()) {
    names += names.empty() ? mode.id : ", " + mode.id;
  }
  for (const GameMode& mode : catalog.standalone()) {
    names += std::format("{}{} (entry {})", names.empty() ? "" : ", ", mode.id, mode.entry);
  }
  core::logInfo("{}",
                core::formatMessage(messages::ModesFound,
                                    catalog.modes().size() + catalog.standalone().size(), names));
  return catalog;
}

ModeCatalog::ModeCatalog(std::vector<GameMode> modes, std::vector<SkippedMode> skipped)
    : skipped_(std::move(skipped)) {
  for (GameMode& mode : modes) {
    (mode.startsInField() ? modes_ : standalone_).push_back(std::move(mode));
  }
  const auto listed = [](const GameMode& a, const GameMode& b) {
    return a.order != b.order ? a.order < b.order : a.id < b.id;
  };
  std::ranges::sort(modes_, listed);
  std::ranges::sort(standalone_, listed);
}

const GameMode* ModeCatalog::find(std::string_view id) const {
  const auto found = std::ranges::find(modes_, id, &GameMode::id);
  return found == modes_.end() ? nullptr : &*found;
}

const GameMode* ModeCatalog::findAny(std::string_view id) const {
  if (const GameMode* listed = find(id)) {
    return listed;
  }
  const auto found = std::ranges::find(standalone_, id, &GameMode::id);
  return found == standalone_.end() ? nullptr : &*found;
}

const GameMode* ModeCatalog::defaultMode() const {
  if (const GameMode* folder = find(DefaultMode)) {
    return folder;
  }
  return modes_.empty() ? nullptr : &modes_.front();
}

} // namespace dwe::game::modes
