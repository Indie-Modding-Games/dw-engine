#pragma once

#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "session_fixture.hpp"
#include "story_lua_fixture.hpp"

namespace story_patch {

inline std::string gamePackFile(std::string_view path) {
  const dwe::assets::DiskFileSystem disk;
  const auto bytes = disk.readFile(std::filesystem::path{DWE_GAME_PACK} / path);
  REQUIRE_MESSAGE(bytes.has_value(), dwe::session::testing::errorOf(bytes));
  return {reinterpret_cast<const char*>(bytes->data()), bytes->size()};
}

// A stand-in script (base/story/<script>) under the game pack's own patch of it. Not movable: the
// VFS points into it.
class PatchPacks {
public:
  // `mod` is the text of a mod's story patch over them; none without it.
  PatchPacks(std::string_view script, std::string_view standIn, std::string_view patch,
             std::string_view mod = {}) {
    memory_.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
    memory_.addFile(std::format("base/story/{}", script), std::string{standIn});
    memory_.addFile("game/pack.yaml", "id: game\nversion: 0.1.0\nlayer: base\npriority: 1\n");
    memory_.addFile(std::format("game/{}", patch), gamePackFile(patch));
    std::vector<dwe::assets::PackLocation> locations;
    for (const std::string_view root : {"base", "game"}) {
      locations.push_back(dwe::assets::PackLocation{.fileSystem = &memory_,
                                                    .root = std::string{root},
                                                    .fillsGaps = false,
                                                    .origin = dwe::assets::PackOrigin::Engine});
    }
    if (!mod.empty()) {
      memory_.addFile("mod/pack.yaml", "id: mod\nversion: 1.0.0\nlayer: mods\napi: \"1.x\"\n");
      memory_.addFile("mod/story/patches/mod.lua", std::string{mod});
      locations.push_back({.fileSystem = &memory_, .root = "mod"});
    }
    auto vfs = dwe::assets::VirtualFileSystem::mount(locations);
    REQUIRE_MESSAGE(vfs.has_value(), story_play::errorText(vfs));
    files_ = std::make_unique<dwe::assets::VirtualFileSystem>(std::move(*vfs));
  }
  PatchPacks(const PatchPacks&) = delete;
  PatchPacks& operator=(const PatchPacks&) = delete;
  PatchPacks(PatchPacks&&) = delete;
  PatchPacks& operator=(PatchPacks&&) = delete;
  ~PatchPacks() = default;

  [[nodiscard]] const dwe::assets::VirtualFileSystem& files() const { return *files_; }

private:
  dwe::assets::MemoryFileSystem memory_;
  std::unique_ptr<dwe::assets::VirtualFileSystem> files_;
};

// Records `calls` in place of the engine's, and answers every menu with `choice`.
inline void publishTalk(story_play::StoryPlay& play, std::initializer_list<std::string_view> calls,
                        std::int64_t choice) {
  for (const std::string_view call : calls) {
    REQUIRE(play.vm().api().publish(dwe::session::StoryNamespace, call,
                                    story_play::recordedCall(play.recorder(), std::string{call})));
  }
  REQUIRE(
      play.vm().api().publish(dwe::session::StoryNamespace, "set_selection",
                              story_play::recordedCall(play.recorder(), "set_selection", choice)));
}

} // namespace story_patch
