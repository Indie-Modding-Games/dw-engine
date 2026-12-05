#include <AssetId.hpp>
#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <CoreStoryModules.hpp>
#include <ScriptVm.hpp>
#include <SessionMessages.hpp>
#include <StoryModules.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace dwe::session {
namespace {

using game::story::SectionRef;
using script::ApiValue;

assets::AssetId moduleId(std::uint16_t script) {
  const auto id = assets::AssetId::parse(std::format("story/{:03}", script));
  DWE_ASSERT(id.has_value());
  return *id;
}

bool packIdIs(const assets::MountedPack& mounted, std::string_view id) {
  return std::string_view{mounted.manifest.id} == id;
}

// The pack a sent section loads in: the one named, or the one that gives its script's module, or
// the first.
core::Result<const assets::MountedPack*> stagingPack(const assets::VirtualFileSystem& files,
                                                     SectionRef section,
                                                     std::optional<std::string_view> pack) {
  const auto& packs = files.packs();
  if (packs.empty()) {
    return core::fail("no pack is mounted");
  }
  auto owner = packs.begin();
  if (pack) {
    owner = std::ranges::find_if(
        packs, [&](const assets::MountedPack& mounted) { return packIdIs(mounted, *pack); });
    if (owner == packs.end()) {
      return core::fail(std::format("no pack '{}' is mounted", *pack));
    }
  } else if (const assets::AssetSource* module = files.resolve(moduleId(section.script))) {
    const auto giver =
        std::ranges::find(packs, module->packId,
                          [](const assets::MountedPack& mounted) { return mounted.manifest.id; });
    owner = giver != packs.end() ? giver : owner;
  }
  return &*owner;
}

} // namespace

core::Result<void> StoryModules::checkModules() const {
  const assets::AssetId first = moduleId(0);
  if (files_->resolve(first) == nullptr) {
    core::logInfo("{}", messages::NoStoryModules);
    return {};
  }
  return checkHeader(first);
}

core::Result<void> StoryModules::checkHeader(const assets::AssetId& id) const {
  const auto bytes = files_->read(id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  const std::string_view text{reinterpret_cast<const char*>(bytes->data()), bytes->size()};
  // An older module still loads while what changed since only adds calls it lacks (a content
  // extracted before the «cancel closes the choice» guard keeps the original's cancel).
  const bool readable = std::ranges::any_of(
      std::views::iota(core::story_modules::OldestReadable, core::story_modules::Version + 1),
      [&](int version) {
        return text.starts_with(std::format("{}{}:", core::story_modules::HeaderPrefix, version));
      });
  if (!readable) {
    return core::fail(messages::formatMessage(messages::StoryModuleOutdated, id.str(),
                                              core::story_modules::HeaderPrefix,
                                              core::story_modules::Version));
  }
  return {};
}

core::Result<const script::ScriptModule*> StoryModules::module(std::uint16_t script) {
  if (const auto loaded = modules_.find(script); loaded != modules_.end()) {
    return &loaded->second;
  }
  const assets::AssetId id = moduleId(script);
  const assets::AssetSource* source = files_->resolve(id);
  const auto pack = source == nullptr ? files_->packs().end()
                                      : std::ranges::find(files_->packs(), source->packId,
                                                          [](const assets::MountedPack& mounted) {
                                                            return mounted.manifest.id;
                                                          });
  if (pack == files_->packs().end()) {
    return core::fail(messages::formatMessage(messages::NoStoryModule, id.str()));
  }
  if (auto checked = checkHeader(id); !checked) {
    return std::unexpected{checked.error()};
  }
  auto environment = vm_->modEnvironment(pack->manifest);
  if (!environment) {
    return std::unexpected{environment.error()};
  }
  auto loaded = environment->loadModule(*files_, id);
  if (!loaded) {
    return std::unexpected{loaded.error()};
  }
  return &modules_.emplace(script, std::move(*loaded)).first->second;
}

void StoryModules::clear() {
  core::logInfo("story: dropping {} loaded modules and {} patches; they load again from the packs",
                modules_.size(), patches_.size());
  patches_.clear();
  modules_.clear();
}

core::Result<script::ScriptCoroutine> StoryModules::open(SectionRef section,
                                                         game::story::SectionHandle handle) {
  const std::array<ApiValue, 2> path{ApiValue{std::string{"sections"}},
                                     ApiValue{static_cast<std::int64_t>(section.section)}};
  const script::ScriptModule* patch = patches_.find(section);
  const bool staged = staged_ && !staged_->handle && staged_->ref.script == section.script &&
                      staged_->ref.section == section.section;
  // The module is optional under a patch: a patch may give a script no pack has.
  const bool needsModule =
      (patch == nullptr && !staged) || files_->resolve(moduleId(section.script)) != nullptr;
  const script::ScriptModule* original = nullptr;
  if (needsModule) {
    const auto loaded = module(section.script);
    if (!loaded) {
      return std::unexpected{loaded.error()};
    }
    original = *loaded;
  }
  if (staged) {
    core::logInfo("[story] script {} section 0x{:04x} runs the section a tool sent", section.script,
                  section.section);
    auto coroutine =
        staged_->module.coroutine(path, script::ModuleFunction{.module = original, .path = path});
    if (coroutine) {
      staged_->handle = handle;
    }
    return coroutine;
  }
  if (patch == nullptr) {
    return original->coroutine(path);
  }
  core::logDebug("[mod:story] script {} section 0x{:04x} runs the patch {}", section.script,
                 section.section, patch->name());
  return patch->coroutine(path, script::ModuleFunction{.module = original, .path = path});
}

core::Result<void> StoryModules::stageSection(SectionRef section, std::string_view source,
                                              std::optional<std::string_view> pack) {
  if (staged_ && staged_->handle) {
    return core::fail("a section sent before still runs");
  }
  const auto owner = stagingPack(*files_, section, pack);
  if (!owner) {
    return std::unexpected{owner.error()};
  }
  auto environment = vm_->modEnvironment((*owner)->manifest);
  if (!environment) {
    return std::unexpected{environment.error()};
  }
  const std::string name = std::format("story_run_{:03}_{:04x}", section.script, section.section);
  auto loaded = environment->loadModuleSource(source, name);
  if (!loaded) {
    return std::unexpected{loaded.error()};
  }
  const std::array<ApiValue, 1> scriptPath{ApiValue{std::string{"script"}}};
  const auto script = loaded->value(scriptPath);
  const auto* number = script ? std::get_if<std::int64_t>(&*script) : nullptr;
  if (number == nullptr || *number != section.script) {
    return core::fail(std::format("the source is not a patch of script {}", section.script));
  }
  const std::array<ApiValue, 1> sectionsPath{ApiValue{std::string{"sections"}}};
  const auto sections = loaded->functionKeys(sectionsPath);
  if (!sections || !std::ranges::contains(*sections, std::int64_t{section.section})) {
    return core::fail(std::format("the source has no section 0x{:04x}", section.section));
  }
  staged_.emplace(StagedSection{.ref = section, .module = std::move(*loaded), .handle = {}});
  return {};
}

} // namespace dwe::session
