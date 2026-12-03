#pragma once

#include <dwe/core/error.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

// The trash bins of the poop cleanup (`field/trash_bins` of the game pack,
// packages/content/schemas/field_trash_bins.schema.json), so a mod can add its own.
namespace dwe::game::carer {

struct TrashBin {
  std::string id;
  std::vector<std::string> maps;
  // The bin's middle on the original's axes (x, z).
  std::int32_t x = 0;
  std::int32_t z = 0;
  std::int32_t facing = 0;
  std::string model;
  bool city = false;

  [[nodiscard]] bool on(std::string_view map) const;
};

[[nodiscard]] core::Result<std::vector<TrashBin>> parseTrashBins(std::string_view yaml);
[[nodiscard]] core::Result<std::vector<TrashBin>>
loadTrashBins(const assets::VirtualFileSystem& vfs);

// The ids of the File City bins, every one needed for Ciudad limpia.
[[nodiscard]] std::vector<std::string> cityBins(const std::vector<TrashBin>& bins);

} // namespace dwe::game::carer
