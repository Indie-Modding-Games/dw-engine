#include "AssetViewer.hpp"

#include <FileSystem.hpp>

#include <imgui.h>

#include <algorithm>
#include <format>
#include <string>

namespace dwe::debug {

namespace {

constexpr float ListWidth = 320.0F;

void viewerTextWrapped(const std::string& text) {
  ImGui::PushTextWrapPos(0.0F);
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopTextWrapPos();
}

} // namespace

void AssetViewer::mount(const std::filesystem::path& folder) {
  const std::string text = assets::pathText(folder);
  text.copy(folder_.data(), folder_.size() - 1);
  folder_[std::min(text.size(), folder_.size() - 1)] = '\0';
  preview_.clear();
  selected_.reset();
  content_.mount(folder);
  list_.rebuild(content_.ids());
}

void AssetViewer::draw(bool& open) {
  ImGui::SetNextWindowPos({270, 40}, ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize({990, 660}, ImGuiCond_FirstUseEver);
  if (!ImGui::Begin("Assets", &open)) {
    ImGui::End();
    return;
  }
  drawFolder();
  const assets::VirtualFileSystem* vfs = content_.files();
  if (vfs == nullptr) {
    ImGui::Separator();
    viewerTextWrapped(
        "Packs come from the disc: `dwx extract <disc image>` writes the base pack to content/base. Then "
        "mount that folder, or a folder of packs, here or with `dwe-game --content <folder>`.");
    ImGui::End();
    return;
  }
  ImGui::BeginChild("ids", {ListWidth, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
  if (list_.draw(content_.ids(), selected_)) {
    preview_.show(*vfs, *selected_);
  }
  ImGui::EndChild();
  ImGui::SameLine();
  ImGui::BeginChild("details", {0, 0}, ImGuiChildFlags_Borders,
                    ImGuiWindowFlags_HorizontalScrollbar);
  drawDetails(*vfs);
  ImGui::EndChild();
  ImGui::End();
}

void AssetViewer::drawFolder() {
  ImGui::SetNextItemWidth(-ImGui::CalcTextSize("Mount").x - (ImGui::GetStyle().FramePadding.x * 2) -
                          ImGui::GetStyle().ItemSpacing.x);
  const bool entered =
      ImGui::InputTextWithHint("##folder", "content folder", folder_.data(), folder_.size(),
                               ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine();
  if (ImGui::Button("Mount") || entered) {
    mount(std::filesystem::path{folder_.data()});
  }
  viewerTextWrapped(content_.status());
}

void AssetViewer::drawDetails(const assets::VirtualFileSystem& vfs) {
  if (!selected_) {
    ImGui::TextUnformatted("Select an asset.");
    return;
  }
  ImGui::TextUnformatted(selected_->str().c_str());
  const auto sources = vfs.sources(*selected_);
  if (sources.empty()) {
    return;
  }
  const assets::AssetSource& winner = sources.back();
  viewerTextWrapped(
      std::format("from pack '{}': {}", winner.packId, assets::pathText(winner.file)));
  for (auto source = sources.rbegin() + 1; source != sources.rend(); ++source) {
    viewerTextWrapped(
        std::format("overrides pack '{}': {}", source->packId, assets::pathText(source->file)));
  }
  ImGui::Separator();
  preview_.draw();
}

} // namespace dwe::debug
