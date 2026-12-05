#include "FirstRunLanguage.hpp"

#include <PlatformLocale.hpp>
#include <TextTable.hpp>

#include <imgui.h>

#include <algorithm>
#include <ranges>

#include "../language.hpp"
#include "FirstRunPanel.hpp"
#include "first_run_constants.hpp"
#include "first_run_text_keys.hpp"
#include "text_tables.hpp"

namespace dwe::app::first_run {
namespace {

// --lang, the saved language or the system's, as the game picks it.
std::string firstLanguage(const std::vector<LanguageChoice>& choices,
                          const std::optional<std::string>& commandLine,
                          const UserSettings& settings) {
  const auto available =
      std::ranges::to<std::vector>(choices | std::views::transform(&LanguageChoice::code));
  return startLanguage(available, commandLine, settings.ui.language, platform::systemLanguage())
      .value_or(std::string{assets::ReferenceLanguage});
}

} // namespace

FirstRunLanguage::FirstRunLanguage(const std::optional<std::string>& commandLine)
    : settingsFile_{userSettingsFile()},
      settings_{settingsFile_ ? loadUserSettings(*settingsFile_) : UserSettings{}},
      choices_{languageChoices()},
      choosing_(!commandLine && !settings_.ui.language && choices_.size() > 1) {
  texts_.load(firstLanguage(choices_, commandLine, settings_));
}

bool FirstRunLanguage::drawStep() {
  bool chosen = false;
  drawHeader(texts_, keys::LanguageTitle, keys::LanguageIntro);
  if (ImGui::BeginTable(LanguageTableId, LanguageColumns)) {
    for (const LanguageChoice& choice : choices_) {
      ImGui::TableNextColumn();
      if (focus_ && choice.code == texts_.language()) {
        ImGui::SetKeyboardFocusHere();
        focus_ = false;
      }
      if (ImGui::Button(choice.name.c_str(), {FillWidth, AutoHeight})) {
        choose(choice.code);
        choosing_ = false;
        chosen = true;
      }
    }
    ImGui::EndTable();
  }
  drawFooter(texts_, keys::LanguageKeys);
  return chosen;
}

void FirstRunLanguage::drawCombo() {
  const auto current = std::ranges::find(choices_, texts_.language(), &LanguageChoice::code);
  const std::string preview = current != choices_.end() ? current->name : texts_.language();
  const float comboWidth = ImGui::GetFontSize() * LanguageComboEms;
  ImGui::SameLine();
  ImGui::SetCursorPosX(ImGui::GetWindowWidth() - comboWidth - ImGui::GetStyle().WindowPadding.x);
  ImGui::SetNextItemWidth(comboWidth);
  if (!ImGui::BeginCombo(LanguageComboId, preview.c_str())) {
    return;
  }
  for (const LanguageChoice& choice : choices_) {
    const bool chosen = texts_.language() == choice.code;
    if (ImGui::Selectable(choice.name.c_str(), chosen) && !chosen) {
      choose(choice.code);
    }
  }
  touchScroll_.dragWindow(ImGui::GetFontSize() * DragScrollEms);
  ImGui::EndCombo();
}

void FirstRunLanguage::choose(std::string_view code) {
  texts_.load(code);
  settings_.ui.language = std::string{code};
  if (settingsFile_) {
    saveUserSettings(*settingsFile_, settings_);
  }
}

} // namespace dwe::app::first_run
