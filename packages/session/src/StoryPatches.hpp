#pragma once

#include <CoreError.hpp>
#include <ScriptCoroutine.hpp>
#include <SectionHost.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {
class AssetId;
struct MountedPack;
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::script {
class ScriptVm;
} // namespace dwe::script

namespace dwe::session {

// The script a patch module wraps: its `script` field, when it is an integer.
[[nodiscard]] std::optional<std::int64_t> patchedScript(const script::ScriptModule& module);
// The sections a patch module wraps: the integer keys of its `sections` functions.
[[nodiscard]] core::Result<std::vector<std::int64_t>>
patchedSections(const script::ScriptModule& module);
// The sections a patch module rewrites: the integer keys of its `rewrites` functions.
[[nodiscard]] core::Result<std::vector<std::int64_t>>
rewrittenSections(const script::ScriptModule& module);

// The packs' patches of the story's sections (story/patches/), loaded the first time a section
// asks: bottom of the stack first, so a later patch of a section wins. A section has two tiers:
// the rewrites take the place of the module's own section, and the `sections` patches run over
// it, with the top rewrite (or the module's section) as their `original`.
class StoryPatches {
public:
  StoryPatches(script::ScriptVm& vm, const assets::VirtualFileSystem& files)
      : vm_{&vm}, files_{&files} {}

  // The patch that runs a section in place of its module's, if any.
  [[nodiscard]] const script::ScriptModule* find(game::story::SectionRef section);
  // The patch whose rewrite takes the place of the module's section, if any.
  [[nodiscard]] const script::ScriptModule* findRewrite(game::story::SectionRef section);
  // The patch that says where `name` faces: the top one with that function in its `faces`.
  [[nodiscard]] const script::ScriptModule* findFacing(std::string_view name);
  // The name of the patch that runs a section: the top `sections` patch, else the rewrite.
  [[nodiscard]] std::optional<std::string> nameOf(game::story::SectionRef section);
  [[nodiscard]] std::size_t size() const { return patches_.size(); }
  // Drops the patches: they load again from the packs on the next section.
  void clear();

private:
  struct Patch {
    script::ScriptModule module;
    std::uint16_t script = 0;
    // What its `faces` says where to look.
    std::vector<std::string> faces;
  };
  using SectionKey = std::pair<std::uint16_t, std::uint16_t>;

  void load();
  void add(const assets::AssetId& id, const assets::MountedPack& pack);

  script::ScriptVm* vm_;
  const assets::VirtualFileSystem* files_;
  bool loaded_ = false;
  std::vector<Patch> patches_;
  std::map<SectionKey, std::size_t> sections_;
  std::map<SectionKey, std::size_t> rewrites_;
};

} // namespace dwe::session
