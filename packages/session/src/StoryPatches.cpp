#include <AssetId.hpp>
#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <ScriptVm.hpp>
#include <SessionMessages.hpp>
#include <SessionStoryLua.hpp>
#include <StoryPatches.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace dwe::session {
namespace {

using script::ApiValue;

struct ReadPatch {
  script::ScriptModule module;
  std::uint16_t script = 0;
  std::vector<std::int64_t> sections;
};

// A patch's module with its script number and the sections it gives, or nothing when the log said
// why it cannot run.
std::optional<ReadPatch> readPatch(script::ScriptVm& vm, const assets::VirtualFileSystem& files,
                                   const assets::AssetId& id, const assets::MountedPack& pack,
                                   const std::string& name) {
  auto environment = script::ModEnvironment::forPack(vm, pack.manifest);
  if (!environment) {
    core::logError("{}", messages::formatMessage(messages::StoryPatchFailed, name,
                                                 environment.error().message));
    return std::nullopt;
  }
  auto loaded = environment->loadModule(files, id);
  if (!loaded) {
    core::logError(
        "{}", messages::formatMessage(messages::StoryPatchFailed, name, loaded.error().message));
    return std::nullopt;
  }
  constexpr std::int64_t Highest = std::numeric_limits<std::uint16_t>::max();
  const std::optional<std::int64_t> number = patchedScript(*loaded);
  if (!number || *number < 0 || *number > Highest) {
    core::logError("{}", messages::formatMessage(messages::StoryPatchNoScript, name));
    return std::nullopt;
  }
  auto sections = patchedSections(*loaded);
  if (!sections) {
    core::logError(
        "{}", messages::formatMessage(messages::StoryPatchFailed, name, sections.error().message));
    return std::nullopt;
  }
  if (const auto outside = std::ranges::find_if(
          *sections, [](std::int64_t section) { return section < 0 || section > Highest; });
      outside != sections->end()) {
    core::logError("{}", messages::formatMessage(messages::StoryPatchBadSection, name, *outside));
    return std::nullopt;
  }
  if (sections->empty()) {
    core::logWarning("{}", messages::formatMessage(messages::StoryPatchEmpty, name));
    return std::nullopt;
  }
  return ReadPatch{.module = std::move(*loaded),
                   .script = static_cast<std::uint16_t>(*number),
                   .sections = std::move(*sections)};
}

} // namespace

std::optional<std::int64_t> patchedScript(const script::ScriptModule& module) {
  const std::array<ApiValue, 1> scriptPath{ApiValue{std::string{"script"}}};
  const auto script = module.value(scriptPath);
  const auto* number = script ? std::get_if<std::int64_t>(&*script) : nullptr;
  return number != nullptr ? std::optional{*number} : std::nullopt;
}

core::Result<std::vector<std::int64_t>> patchedSections(const script::ScriptModule& module) {
  const std::array<ApiValue, 1> sectionsPath{ApiValue{std::string{"sections"}}};
  return module.functionKeys(sectionsPath);
}

void StoryPatches::load() {
  if (std::exchange(loaded_, true)) {
    return;
  }
  // Within a pack, by id.
  std::vector<std::pair<std::size_t, assets::AssetId>> found;
  for (const assets::AssetId& id : files_->ids()) {
    if (!id.str().starts_with(StoryPatchFolder)) {
      continue;
    }
    const assets::AssetSource* source = files_->resolve(id);
    const auto pack =
        std::ranges::find(files_->packs(), source->packId,
                          [](const assets::MountedPack& mounted) { return mounted.manifest.id; });
    DWE_ASSERT(pack != files_->packs().end());
    found.emplace_back(static_cast<std::size_t>(pack - files_->packs().begin()), id);
  }
  std::ranges::stable_sort(found, {}, &std::pair<std::size_t, assets::AssetId>::first);
  for (const auto& [pack, id] : found) {
    add(id, files_->packs()[pack]);
  }
}

void StoryPatches::add(const assets::AssetId& id, const assets::MountedPack& pack) {
  const std::string name = std::format("{}:{}", pack.manifest.id, id.str());
  std::optional<ReadPatch> read = readPatch(*vm_, *files_, id, pack, name);
  if (!read) {
    return;
  }
  const std::size_t index = patches_.size();
  patches_.push_back(Patch{.module = std::move(read->module), .script = read->script});
  std::string listed;
  for (const std::int64_t section : read->sections) {
    const SectionKey key{read->script, static_cast<std::uint16_t>(section)};
    if (const auto earlier = sections_.find(key); earlier != sections_.end()) {
      core::logWarning("{}",
                       messages::formatMessage(messages::StoryPatchShadowed, read->script, section,
                                               name, patches_[earlier->second].module.name()));
    }
    sections_.insert_or_assign(key, index);
    listed += std::format("{}0x{:04x}", listed.empty() ? "" : ", ", section);
  }
  core::logInfo("{}",
                messages::formatMessage(messages::StoryPatchLoaded, name, read->script, listed));
}

const script::ScriptModule* StoryPatches::find(game::story::SectionRef section) {
  load();
  const auto patched = sections_.find({section.script, section.section});
  return patched == sections_.end() ? nullptr : &patches_[patched->second].module;
}

std::optional<std::string> StoryPatches::nameOf(game::story::SectionRef section) {
  const script::ScriptModule* patch = find(section);
  return patch != nullptr ? std::optional<std::string>{patch->name()} : std::nullopt;
}

void StoryPatches::clear() {
  sections_.clear();
  patches_.clear();
  loaded_ = false;
}

} // namespace dwe::session
