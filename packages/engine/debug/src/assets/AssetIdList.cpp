#include "AssetIdList.hpp"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <format>
#include <string_view>

namespace dwe::debug {

namespace {

constexpr std::string_view TopLevelGroup = "(top level)";

std::string_view groupOf(std::string_view id) {
  const std::size_t slash = id.find('/');
  return slash == std::string_view::npos ? TopLevelGroup : id.substr(0, slash);
}

std::string lowered(std::string text) {
  std::ranges::transform(text, text.begin(), [](char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  });
  return text;
}

} // namespace

void AssetIdList::rebuild(std::span<const assets::AssetId> ids) {
  const std::string filter = lowered(std::string{filter_.data()});
  visible_.clear();
  groups_.clear();
  // Ids are sorted and '/' sorts before every other character they may have, so the ids of a folder
  // are together. Ids without a folder may fall between them, so they go last, in a group of their
  // own.
  for (const bool topLevel : {false, true}) {
    for (std::size_t index = 0; index < ids.size(); ++index) {
      const std::string& id = ids[index].str();
      const std::string_view group = groupOf(id);
      if ((group == TopLevelGroup) != topLevel || !id.contains(filter)) {
        continue;
      }
      if (groups_.empty() || groups_.back().name != group) {
        groups_.push_back(
            Group{.name = std::string{group}, .begin = visible_.size(), .end = visible_.size()});
      }
      visible_.push_back(index);
      groups_.back().end = visible_.size();
    }
  }
  expandGroups_ = !filter.empty();
}

bool AssetIdList::draw(std::span<const assets::AssetId> ids,
                       std::optional<assets::AssetId>& selected) {
  ImGui::SetNextItemWidth(-1);
  if (ImGui::InputTextWithHint("##filter", "filter", filter_.data(), filter_.size())) {
    rebuild(ids);
  }
  ImGui::TextUnformatted(std::format("{} of {} ids", visible_.size(), ids.size()).c_str());
  ImGui::BeginChild("tree");
  bool changed = false;
  for (const Group& group : groups_) {
    if (expandGroups_) {
      ImGui::SetNextItemOpen(true);
    }
    const std::string label =
        std::format("{} ({})##{}", group.name, group.end - group.begin, group.name);
    if (ImGui::TreeNode(label.c_str())) {
      changed = drawRows(ids, group, selected) || changed;
      ImGui::TreePop();
    }
  }
  expandGroups_ = false;
  ImGui::EndChild();
  return changed;
}

bool AssetIdList::drawRows(std::span<const assets::AssetId> ids, const Group& group,
                           std::optional<assets::AssetId>& selected) const {
  bool changed = false;
  // Only the rows on screen are built, so a pack with thousands of assets stays fast.
  ImGuiListClipper clipper;
  clipper.Begin(static_cast<int>(group.end - group.begin));
  while (clipper.Step()) {
    for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
      const assets::AssetId& id = ids[visible_[group.begin + static_cast<std::size_t>(row)]];
      const std::string_view name = group.name == TopLevelGroup
                                        ? id.str()
                                        : std::string_view{id.str()}.substr(group.name.size() + 1);
      if (ImGui::Selectable(std::string{name}.c_str(), selected == id) && selected != id) {
        selected = id;
        changed = true;
      }
    }
  }
  return changed;
}

} // namespace dwe::debug
