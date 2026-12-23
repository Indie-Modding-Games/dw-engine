#include <CoreLog.hpp>
#include <MapTable.hpp>
#include <SessionConstants.hpp>
#include <SessionPackRecord.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <ranges>
#include <set>
#include <string_view>
#include <utility>

namespace dwe::session {

namespace {

constexpr std::string_view PackRecordContext = "the packs section";
constexpr std::string_view VersionKey = "version";

core::Result<std::vector<SavedPack>> parseSavedPacks(const core::YamlNode& state) {
  assets::YamlReader reader;
  std::vector<SavedPack> saved;
  for (const core::YamlNode& entry : reader.sequence(state, PackRecordContext)) {
    if (reader.expectKeys(entry, "a saved pack", {IdKey, VersionKey})) {
      saved.push_back({.id = reader.text(reader.field(entry, IdKey)),
                       .version = reader.text(reader.field(entry, VersionKey))});
    }
  }
  return reader.finish(std::move(saved), PackRecordContext);
}

std::string versionText(const assets::Version& version) {
  return std::format("{}.{}.{}", version.major, version.minor, version.patch);
}

bool packMounted(const assets::VirtualFileSystem& files, std::string_view pack) {
  return std::ranges::any_of(files.packs(), [pack](const assets::MountedPack& mounted) {
    return mounted.manifest.id == pack;
  });
}

} // namespace

core::Result<core::YamlNode> PackRecord::write() const {
  core::YamlNode packs = core::YamlNode::sequence();
  if (files_ != nullptr) {
    for (const assets::MountedPack& pack : files_->packs()) {
      core::YamlNode entry = core::YamlNode::mapping();
      entry.set(std::string{IdKey}, core::YamlNode::scalar(pack.manifest.id));
      entry.set(std::string{VersionKey},
                core::YamlNode::scalar(versionText(pack.manifest.version)));
      packs.append(std::move(entry));
    }
  }
  return packs;
}

core::Result<void> PackRecord::read(const core::YamlNode& state) {
  return parseSavedPacks(state).transform([](const std::vector<SavedPack>&) {});
}

std::vector<SavedPack> savedPacksOf(const game::save::SaveFile& file) {
  const auto section = file.sections.find(std::string{PacksSectionName});
  if (section == file.sections.end()) {
    return {};
  }
  return parseSavedPacks(section->second.state).value_or(std::vector<SavedPack>{});
}

std::vector<std::string> packsUnknownTo(const game::save::SaveFile& file,
                                        const assets::VirtualFileSystem& files) {
  const std::vector<SavedPack> saved = savedPacksOf(file);
  const auto packs = files.packs() | std::views::transform(&assets::MountedPack::manifest);

  // A pack may stand below one it needs (priorities), so both sets grow until nothing is added.
  std::set<std::string_view> played;
  const auto play = [&](const assets::PackManifest& pack) {
    if (!played.contains(pack.id) && !std::ranges::contains(saved, pack.id, &SavedPack::id)) {
      return false;
    }
    const std::size_t before = played.size();
    played.insert(pack.id);
    for (const assets::PackDependency& needed : pack.dependencies) {
      played.insert(needed.id);
    }
    return played.size() > before;
  };
  while (std::ranges::count_if(packs, play) > 0) {
  }
  std::set<std::string_view> unknown;
  const auto leave = [&](const assets::PackManifest& pack) {
    const bool leaves =
        (pack.expansion && !played.contains(pack.id)) ||
        std::ranges::any_of(pack.dependencies, [&unknown](const assets::PackDependency& needed) {
          return unknown.contains(needed.id);
        });
    return leaves && unknown.insert(pack.id).second;
  };
  while (std::ranges::count_if(packs, leave) > 0) {
  }
  return packs | std::views::transform(&assets::PackManifest::id) |
         std::views::filter([&unknown](const std::string& id) { return unknown.contains(id); }) |
         std::ranges::to<std::vector<std::string>>();
}

bool dropPlaceOffMountedMaps(std::optional<FieldPlace>& place,
                             const assets::VirtualFileSystem& files) {
  if (!place) {
    return false;
  }
  const std::string_view map = place->map;
  const std::size_t colon = map.find(':');
  if (colon == std::string_view::npos) {
    return false;
  }
  bool missing = !packMounted(files, map.substr(0, colon));
  if (!missing) {
    auto table = assets::loadMapTable(files);
    missing = table && table->find(map) == nullptr;
  }
  if (!missing) {
    return false;
  }
  core::logWarning("save: the game was saved on map '{}', which no mounted pack has; it goes on at "
                   "the field's start",
                   map);
  place.reset();
  return true;
}

} // namespace dwe::session
