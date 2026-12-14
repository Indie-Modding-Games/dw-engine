#pragma once

#include <CoreError.hpp>
#include <ScriptCoroutine.hpp>
#include <SectionHost.hpp>
#include <StoryAddedMaps.hpp>
#include <StoryPatches.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::assets {
class AssetId;
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::script {
class ScriptVm;
} // namespace dwe::script

namespace dwe::session {

// The story's Lua modules (story/NNN), their patches, the story modules of the maps packs add
// (StoryAddedMaps.hpp) and a section a tool sent: what a section's coroutine runs.
class StoryModules {
public:
  StoryModules(script::ScriptVm& vm, const assets::VirtualFileSystem& files)
      : vm_{&vm}, files_{&files}, patches_{vm, files}, addedMaps_{files} {}

  // Whether the packs' story modules come from this engine's dwx: the first one (script 0, which
  // the base pack always has) must carry its header, so outdated content stops the game when it
  // starts. Packs without story modules pass, and the log says no section can run.
  [[nodiscard]] core::Result<void> checkModules() const;
  // The patch that runs a section, as `pack:asset id`, or nothing when the module's own runs.
  [[nodiscard]] std::optional<std::string> patchOf(game::story::SectionRef section) {
    return patches_.nameOf(section);
  }
  // Drops the loaded modules and patches: they load again from the packs on the next section.
  void clear();
  // The number of a map by its id (an added map's is the engine's), for the orders that take one.
  [[nodiscard]] std::optional<std::int32_t> mapNumber(std::string_view id) {
    return addedMaps_.numberOf(id);
  }
  // A tool's one-shot section (the control channel's story_run with code,
  // apps/docs/guides/remote-control.md): `source` is a story patch for the section's script (the
  // shape of StoryPatchFolder's files) that has the section. The next start of that section runs
  // the source's function instead of the packs' (with theirs as `original`), once; it stays loaded
  // until that section closes. It loads in the environment of `pack`, or of the pack that gives
  // the script's module (the first pack when none does). Fails when the source does not load, is
  // for another script or lacks the section, and while a staged section runs.
  core::Result<void> stageSection(game::story::SectionRef section, std::string_view source,
                                  std::optional<std::string_view> pack = std::nullopt);
  // Drops a staged section that has not started.
  void unstageSection() {
    if (staged_ && !staged_->handle) {
      staged_.reset();
    }
  }
  // Whether a staged section waits for its start.
  [[nodiscard]] bool hasStagedSection() const { return staged_.has_value() && !staged_->handle; }
  // The coroutine of a section: a sent one, a patch or its module's; `handle` is the one it runs
  // as.
  core::Result<script::ScriptCoroutine> open(game::story::SectionRef section,
                                             game::story::SectionHandle handle);
  // A section closed: a sent section that ran is over.
  void closed(game::story::SectionHandle handle) {
    if (staged_ && staged_->handle == handle) {
      staged_.reset();
    }
  }

private:
  // A section a tool sent (stageSection), and the handle it runs as once started.
  struct StagedSection {
    game::story::SectionRef ref;
    script::ScriptModule module;
    std::optional<game::story::SectionHandle> handle;
  };

  core::Result<const script::ScriptModule*> module(std::uint16_t script);
  [[nodiscard]] core::Result<void> checkHeader(const assets::AssetId& id) const;
  // An added map's map-head section: set_script of the map's script, then its on_enter.
  core::Result<script::ScriptCoroutine> openMapHead(const AddedMapStory& map);

  script::ScriptVm* vm_;
  const assets::VirtualFileSystem* files_;
  std::map<std::uint16_t, script::ScriptModule> modules_;
  StoryPatches patches_;
  AddedMapStories addedMaps_;
  // The map-head sections of the added maps, by map number.
  std::map<std::int32_t, script::ScriptModule> mapHeads_;
  std::optional<StagedSection> staged_;
};

} // namespace dwe::session
