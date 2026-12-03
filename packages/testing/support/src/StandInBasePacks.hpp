#pragma once

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/virtual_file_system.hpp>

#include <array>
#include <filesystem>
#include <format>
#include <initializer_list>
#include <memory>
#include <string_view>
#include <utility>

#include "TestPackMount.hpp"

namespace dwe::test_support {

// The tables the original ruleset names, by role (rules/original/ruleset.yaml).
inline constexpr std::array<std::string_view, 8> OriginalTableRoles{
    "digimon", "evolution", "raise", "training", "moves", "items", "item_effects", "shops"};

// A pack folder (the game pack) mounted over a stand-in base pack whose tables are empty, so the
// tests need no disc; `baseFiles` adds documents to the base pack, by path inside it. Not movable:
// the file systems must stay where the mounted packs point.
class StandInBasePacks {
public:
  explicit StandInBasePacks(
      const std::filesystem::path& pack,
      std::initializer_list<std::pair<std::string_view, std::string_view>> baseFiles = {}) {
    memory_.addFile("base/pack.yaml", "id: base\nversion: 0.1.0\nlayer: base\n");
    for (const std::string_view role : OriginalTableRoles) {
      memory_.addFile(std::format("base/data/{}.yaml", role), std::format("{}: []\n", role));
    }
    for (const auto& [path, text] : baseFiles) {
      memory_.addFile(std::format("base/{}", path), text);
    }
    const std::array<assets::PackLocation, 2> packs{
        assets::PackLocation{.fileSystem = &memory_,
                             .root = "base",
                             .fillsGaps = false,
                             .origin = assets::PackOrigin::Engine},
        assets::PackLocation{.fileSystem = &disk_,
                             .root = pack,
                             .fillsGaps = false,
                             .origin = assets::PackOrigin::Engine}};
    files_ = mountTestPacks(packs);
  }
  StandInBasePacks(const StandInBasePacks&) = delete;
  StandInBasePacks& operator=(const StandInBasePacks&) = delete;
  StandInBasePacks(StandInBasePacks&&) = delete;
  StandInBasePacks& operator=(StandInBasePacks&&) = delete;
  ~StandInBasePacks() = default;

  [[nodiscard]] const assets::VirtualFileSystem& files() const { return *files_; }

private:
  assets::MemoryFileSystem memory_;
  assets::DiskFileSystem disk_;
  std::unique_ptr<assets::VirtualFileSystem> files_;
};

} // namespace dwe::test_support
