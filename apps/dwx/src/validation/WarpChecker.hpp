#pragma once

#include <AssetId.hpp>
#include <CoreYaml.hpp>
#include <MapTable.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// Where the warps of a map lead (assets/map_warps.hpp): a dead warp, two targets that disagree or
// one that names no map, in the map as the game loads it, with the packs' patches. A problem of an
// exit that a patch changed is the patch's. A map that does not load is checkContent's to report.
class WarpChecker {
public:
  WarpChecker(const assets::VirtualFileSystem& stack, ValidationLog& log)
      : stack_(&stack), log_(&log) {}

  void check(const assets::AssetId& id, const std::string& file, const core::YamlNode& document);

private:
  // A problem of an exit, at the change of a pack's patch that names it.
  void addPatchProblem(std::string_view mapId, std::string_view pack, std::int32_t exit,
                       std::string message);

  // The composed map table, read the first time; nullptr when the packs have none or it does not
  // compose.
  const assets::MapTable* mapTable();

  const assets::VirtualFileSystem* stack_;
  ValidationLog* log_;
  bool mapTableRead_ = false;
  std::optional<assets::MapTable> mapTable_;
};

} // namespace dwe::dwx::validation
