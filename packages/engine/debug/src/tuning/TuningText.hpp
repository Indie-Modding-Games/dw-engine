#pragma once

#include <imgui.h>

#include <string>

namespace dwe::debug {

// The colours of the tuning panel's lines: refusals, accepted changes and side notes.
inline constexpr ImVec4 TuningErrorColor{1.0F, 0.4F, 0.4F, 1.0F};
inline constexpr ImVec4 TuningStatusColor{0.5F, 0.9F, 0.5F, 1.0F};
inline constexpr ImVec4 TuningDimColor{0.6F, 0.6F, 0.6F, 1.0F};

inline void textLine(const std::string& text) {
  ImGui::TextUnformatted(text.c_str());
}

// A wrapped line in a colour.
inline void coloredLine(const ImVec4& color, const std::string& text) {
  ImGui::PushStyleColor(ImGuiCol_Text, color);
  ImGui::PushTextWrapPos(0.0F);
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
}

} // namespace dwe::debug
