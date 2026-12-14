#include <AssetId.hpp>
#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <CoreStoryModules.hpp>
#include <ScriptVm.hpp>
#include <SessionMessages.hpp>
#include <SessionStoryLua.hpp>
#include <StoryModules.hpp>
#include <StoryPatches.hpp>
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

// The pack that gives an asset, or nullptr.
const assets::MountedPack* givingPack(const assets::VirtualFileSystem& files,
                                      const assets::AssetId& id) {
  const assets::AssetSource* source = files.resolve(id);
  if (source == nullptr) {
    return nullptr;
  }
  const auto pack =
      std::ranges::find(files.packs(), source->packId,
                        [](const assets::MountedPack& mounted) { return mounted.manifest.id; });
  return pack == files.packs().end() ? nullptr : &*pack;
}

// The asset of a script's module: story/NNN, or an added map's story.
assets::AssetId moduleAsset(AddedMapStories& maps, std::uint16_t script) {
  if (const std::optional<AddedMapStory> map = maps.byScript(script)) {
    return map->module;
  }
  return moduleId(script);
}

// An added map's map-head section, in its pack's environment: it sets the map's script up, as the
// original's map-head sections begin, and runs the module's on_enter (its argument).
constexpr std::string_view MapHeadSource = R"lua(local story <const> = story
return {{ sections = {{ [{0}] = function(on_enter)
  story.set_script({1}, {0})
  if on_enter ~= nil then
    on_enter()
  end
  return story.ENDED
end }} }}
)lua";
// The head of an added map without a story module.
constexpr std::string_view EmptyMapHeadSource = R"lua(local story <const> = story
return {{ sections = {{ [{0}] = function()
  return story.ENDED
end }} }}
)lua";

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
  const bool addedMap = addedMaps_.byScript(script).has_value();
  const assets::AssetId id = moduleAsset(addedMaps_, script);
  const assets::MountedPack* pack = givingPack(*files_, id);
  if (pack == nullptr) {
    return core::fail(messages::formatMessage(messages::NoStoryModule, id.str()));
  }
  // An added map's story is written by hand, not by dwx.
  if (auto checked = addedMap ? core::Result<void>{} : checkHeader(id); !checked) {
    return std::unexpected{checked.error()};
  }
  auto environment = script::ModEnvironment::forPack(*vm_, pack->manifest);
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
  mapHeads_.clear();
  modules_.clear();
  addedMaps_.clear();
}

core::Result<script::ScriptCoroutine> StoryModules::openMapHead(const AddedMapStory& map) {
  const assets::MountedPack* pack = givingPack(*files_, map.module);
  const script::ScriptModule* story = nullptr;
  if (pack != nullptr) {
    const auto loaded = module(map.script);
    if (!loaded) {
      return std::unexpected{loaded.error()};
    }
    story = *loaded;
  }
  auto head = mapHeads_.find(map.number);
  if (head == mapHeads_.end()) {
    DWE_ASSERT(!files_->packs().empty());
    auto environment = script::ModEnvironment::forPack(
        *vm_, (pack != nullptr ? *pack : files_->packs().front()).manifest);
    if (!environment) {
      return std::unexpected{environment.error()};
    }
    auto loaded = environment->loadModuleSource(
        story != nullptr ? std::format(MapHeadSource, map.number, map.script)
                         : std::format(EmptyMapHeadSource, map.number),
        std::format("map_head_{}", map.map));
    if (!loaded) {
      return std::unexpected{loaded.error()};
    }
    head = mapHeads_.emplace(map.number, std::move(*loaded)).first;
  }
  const std::array<ApiValue, 2> path{ApiValue{std::string{"sections"}},
                                     ApiValue{std::int64_t{map.number}}};
  if (story == nullptr) {
    core::logDebug("[mod:story] map {} ({}) has no {}", map.map, map.number, map.module.str());
    return head->second.coroutine(path);
  }
  core::logDebug("[mod:story] map {} ({}) enters with {}", map.map, map.number, map.module.str());
  const std::array<ApiValue, 1> onEnter{ApiValue{std::string{"on_enter"}}};
  return head->second.coroutine(path, script::ModuleFunction{.module = story, .path = onEnter});
}

core::Result<script::ScriptCoroutine> StoryModules::open(SectionRef section,
                                                         game::story::SectionHandle handle) {
  if (section.script == game::story::MapHeadScript) {
    if (const std::optional<AddedMapStory> map = addedMaps_.byNumber(section.section)) {
      return openMapHead(*map);
    }
  }
  const std::array<ApiValue, 2> path{ApiValue{std::string{StoryPatchSections}},
                                     ApiValue{static_cast<std::int64_t>(section.section)}};
  const std::array<ApiValue, 2> rewritePath{ApiValue{std::string{StoryPatchRewrites}}, path[1]};
  const script::ScriptModule* patch = patches_.find(section);
  const script::ScriptModule* rewrite = patches_.findRewrite(section);
  const bool staged = staged_ && !staged_->handle && staged_->ref.script == section.script &&
                      staged_->ref.section == section.section;
  // The module is optional under a patch: a patch may give a script no pack has.
  const bool needsModule = (patch == nullptr && rewrite == nullptr && !staged) ||
                           files_->resolve(moduleAsset(addedMaps_, section.script)) != nullptr;
  const script::ScriptModule* original = nullptr;
  if (needsModule) {
    const auto loaded = module(section.script);
    if (!loaded) {
      return std::unexpected{loaded.error()};
    }
    original = *loaded;
  }
  // What a `sections` patch wraps: the top rewrite, else the module's own section.
  const script::ModuleFunction below =
      rewrite != nullptr ? script::ModuleFunction{.module = rewrite, .path = rewritePath}
                         : script::ModuleFunction{.module = original, .path = path};
  if (staged) {
    core::logInfo("[story] script {} section 0x{:04x} runs the section a tool sent", section.script,
                  section.section);
    auto coroutine = staged_->module.coroutine(path, below);
    if (coroutine) {
      staged_->handle = handle;
    }
    return coroutine;
  }
  if (patch == nullptr && rewrite != nullptr) {
    core::logDebug("[mod:story] script {} section 0x{:04x} runs the rewrite {}", section.script,
                   section.section, rewrite->name());
    return rewrite->coroutine(rewritePath);
  }
  if (patch == nullptr) {
    return original->coroutine(path);
  }
  core::logDebug("[mod:story] script {} section 0x{:04x} runs the patch {}", section.script,
                 section.section, patch->name());
  return patch->coroutine(path, below);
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
  auto environment = script::ModEnvironment::forPack(*vm_, (*owner)->manifest);
  if (!environment) {
    return std::unexpected{environment.error()};
  }
  const std::string name = std::format("story_run_{:03}_{:04x}", section.script, section.section);
  auto loaded = environment->loadModuleSource(source, name);
  if (!loaded) {
    return std::unexpected{loaded.error()};
  }
  if (patchedScript(*loaded) != std::int64_t{section.script}) {
    return core::fail(std::format("the source is not a patch of script {}", section.script));
  }
  const auto sections = patchedSections(*loaded);
  if (!sections || !std::ranges::contains(*sections, std::int64_t{section.section})) {
    return core::fail(std::format("the source has no section 0x{:04x}", section.section));
  }
  staged_.emplace(StagedSection{.ref = section, .module = std::move(*loaded), .handle = {}});
  return {};
}

} // namespace dwe::session
