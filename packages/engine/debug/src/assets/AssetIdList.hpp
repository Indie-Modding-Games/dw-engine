#pragma once

#include <AssetId.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dwe::debug {

// The asset viewer's list of ids: filtered by what is typed and grouped by their first segment.
class AssetIdList {
public:
  // Rebuilds the groups for the ids of newly mounted packs.
  void rebuild(std::span<const assets::AssetId> ids);

  // Builds the filter and the groups' trees. Whether a click selected another id.
  [[nodiscard]] bool draw(std::span<const assets::AssetId> ids,
                          std::optional<assets::AssetId>& selected);

private:
  struct Group {
    std::string name;
    // The range of visible_ that belongs to the group.
    std::size_t begin;
    std::size_t end;
  };

  [[nodiscard]] bool drawRows(std::span<const assets::AssetId> ids, const Group& group,
                              std::optional<assets::AssetId>& selected) const;

  std::array<char, 128> filter_{};
  // Indices into the ids of those that pass the filter, by group.
  std::vector<std::size_t> visible_;
  std::vector<Group> groups_;
  bool expandGroups_ = false;
};

} // namespace dwe::debug
