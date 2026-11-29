#pragma once

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "session_fixture.hpp"
#include "story_lua_fixture.hpp"

// A game pack's story patch over a stand-in of the script it patches.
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
  PatchPacks(std::string_view script, std::string_view standIn, std::string_view patch) {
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

} // namespace story_patch
