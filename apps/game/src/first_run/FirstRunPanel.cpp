#include "FirstRunPanel.hpp"

#include <imgui.h>

#include <algorithm>

#include "first_run_constants.hpp"

namespace dwe::app::first_run {
namespace {

constexpr ImGuiWindowFlags PanelFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                        ImGuiWindowFlags_NoSavedSettings;

} // namespace

void beginPanel() {
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::GetStyle().FontScaleMain = std::max(MinimumScale, viewport->Size.y / ReferenceHeight);
  ImGui::SetNextWindowPos({viewport->Pos.x + (viewport->Size.x * PanelCentre),
                           viewport->Pos.y + (viewport->Size.y * PanelCentre)},
                          ImGuiCond_Always, {PanelCentre, PanelCentre});
  ImGui::SetNextWindowSize({viewport->Size.x * PanelWidth, viewport->Size.y * PanelHeight},
                           ImGuiCond_Always);
  ImGui::Begin(PanelId, nullptr, PanelFlags);
}

void textWrapped(const std::string& text) {
  ImGui::TextWrapped("%s", text.c_str());
}

void textDisabled(const std::string& text) {
  ImGui::TextDisabled("%s", text.c_str());
}

void drawHeader(const Texts& texts, std::string_view title, std::string_view intro) {
  ImGui::PushFont(nullptr, TitleSize);
  ImGui::TextUnformatted(texts(title).c_str());
  ImGui::PopFont();
  ImGui::Separator();
  ImGui::Spacing();
  textWrapped(texts(intro));
  ImGui::Spacing();
}

void drawFooter(const Texts& texts, std::string_view hint) {
  ImGui::SetCursorPosY(ImGui::GetWindowHeight() -
                       (ImGui::GetFrameHeightWithSpacing() * FooterRows));
  ImGui::Separator();
  textDisabled(texts(hint));
}

} // namespace dwe::app::first_run
