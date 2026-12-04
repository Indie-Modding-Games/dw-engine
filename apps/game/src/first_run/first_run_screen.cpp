#include "first_run_screen.hpp"

#include <dwe/assets/file_system.hpp>
#include <dwe/core/message.hpp>
#include <dwe/platform/locale.hpp>

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <ranges>
#include <utility>
#include <variant>

#include "../language.hpp"
#include "../touch/imgui_touch_scroll.hpp"
#include "file_dialog.hpp"
#include "first_run_text_keys.hpp"
#include "imgui_session.hpp"
#include "problem_text.hpp"
#include "text_tables.hpp"
#include "typed_path.hpp"

namespace dwe::app::first_run {
namespace {

constexpr ImGuiWindowFlags PanelFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                        ImGuiWindowFlags_NoSavedSettings;

// --lang, the saved language or the system's, as the game picks it.
std::string firstLanguage(const std::vector<LanguageChoice>& choices,
                          const std::optional<std::string>& commandLine,
                          const UserSettings& settings) {
  const auto available =
      std::ranges::to<std::vector>(choices | std::views::transform(&LanguageChoice::code));
  return startLanguage(available, commandLine, settings.ui.language, platform::systemLanguage())
      .value_or(std::string{assets::ReferenceLanguage});
}

void textWrapped(const std::string& text) {
  ImGui::TextWrapped("%s", text.c_str());
}

void textDisabled(const std::string& text) {
  ImGui::TextDisabled("%s", text.c_str());
}

} // namespace

FirstRunScreen::FirstRunScreen(platform::Platform& platform, platform::Window& window,
                               rhi::Device& device, const std::optional<std::string>& language)
    : platform_{&platform}, window_{&window}, device_{&device}, settingsFile_{userSettingsFile()},
      settings_{settingsFile_ ? loadUserSettings(*settingsFile_) : UserSettings{}},
      choices_{languageChoices()},
      choosingLanguage_(!language && !settings_.ui.language && choices_.size() > 1) {
  texts_.load(firstLanguage(choices_, language, settings_));
  // The very first start, before any language was chosen (none saved, no --lang), asks for it.

  if (const auto& image = driver_.previousImage()) {
    setPath(assets::pathText(*image));
  }
}

core::Result<std::optional<std::filesystem::path>> FirstRunScreen::run() {
  const auto session = ImGuiSession::create(*window_, *device_, texts_.language());
  if (!session) {
    return std::unexpected{session.error()};
  }
  for (;;) {
    const bool quit = takeEvents();
    const bool working = driver_.working();
    if (quit) {
      // Leaving stops a running install and removes what it wrote (DiscInstall's destructor).
      return std::optional<std::filesystem::path>{};
    }
    if (auto installed = driver_.poll()) {
      return installed;
    }
    const PanelInput input = drawFrame(working);
    if (input.install && !working) {
      driver_.begin(typedPath(path_.data()));
    }
    if (input.leave || (!working && ImGui::IsKeyPressed(ImGuiKey_Escape, false))) {
      return std::optional<std::filesystem::path>{};
    }
    present();
  }
}

bool FirstRunScreen::takeEvents() {
  events_.clear();
  platform_->pollEvents(events_, [&](const SDL_Event& raw) {
    ImGui_ImplSDL3_ProcessEvent(&raw);
    if (raw.type == SDL_EVENT_DROP_FILE && raw.drop.data != nullptr) {
      setPath(raw.drop.data);
    }
  });
  if (const auto picked = takePickedFile()) {
    setPath(*picked);
    driver_.forgetFailure();
  }
  return std::ranges::any_of(events_, [](const platform::Event& event) {
    return std::holds_alternative<platform::QuitRequested>(event);
  });
}

FirstRunScreen::PanelInput FirstRunScreen::drawFrame(bool working) {
  ImGui_ImplVulkan_NewFrame();
  ImGui_ImplSDL3_NewFrame();
  ImGui::NewFrame();
  beginPanel();
  PanelInput input;
  if (choosingLanguage_) {
    drawLanguageStep();
  } else {
    input = drawDiscStep(working);
  }
  ImGui::End();
  ImGui::Render();
  return input;
}

void FirstRunScreen::beginPanel() {
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::GetStyle().FontScaleMain = std::max(MinimumScale, viewport->Size.y / ReferenceHeight);
  ImGui::SetNextWindowPos({viewport->Pos.x + (viewport->Size.x * PanelCentre),
                           viewport->Pos.y + (viewport->Size.y * PanelCentre)},
                          ImGuiCond_Always, {PanelCentre, PanelCentre});
  ImGui::SetNextWindowSize({viewport->Size.x * PanelWidth, viewport->Size.y * PanelHeight},
                           ImGuiCond_Always);
  ImGui::Begin(PanelId, nullptr, PanelFlags);
}

void FirstRunScreen::drawLanguageStep() {
  drawHeader(keys::LanguageTitle, keys::LanguageIntro);
  if (ImGui::BeginTable(LanguageTableId, LanguageColumns)) {
    for (const LanguageChoice& choice : choices_) {
      ImGui::TableNextColumn();
      if (focusLanguage_ && choice.code == texts_.language()) {
        ImGui::SetKeyboardFocusHere();
        focusLanguage_ = false;
      }
      if (ImGui::Button(choice.name.c_str(), {FillWidth, AutoHeight})) {
        chooseLanguage(choice.code);
        choosingLanguage_ = false;
        focusPath_ = true;
      }
    }
    ImGui::EndTable();
  }
  drawFooter(keys::LanguageKeys);
}

FirstRunScreen::PanelInput FirstRunScreen::drawDiscStep(bool working) {
  const bool updating = driver_.updating();
  drawHeader(updating ? keys::UpdateTitle : keys::Title,
             updating ? keys::UpdateIntro : keys::Intro);
  textWrapped(texts_(keys::Space));
  drawDestination();
  ImGui::Spacing();
  ImGui::Separator();
  ImGui::Spacing();
  const PanelInput input = drawImageForm(working);
  ImGui::Spacing();
  drawProgress();
  drawFooter(keys::Keys);
  drawLanguageCombo();
  return input;
}

void FirstRunScreen::drawHeader(std::string_view title, std::string_view intro) const {
  ImGui::PushFont(nullptr, TitleSize);
  ImGui::TextUnformatted(texts_(title).c_str());
  ImGui::PopFont();
  ImGui::Separator();
  ImGui::Spacing();
  textWrapped(texts_(intro));
  ImGui::Spacing();
}

void FirstRunScreen::drawDestination() const {
  const auto destination = driver_.destination();
  if (!destination) {
    return;
  }
  const std::array arguments{localization::TextArgument{.name = keys::FolderArgument,
                                                        .value = assets::pathText(*destination)}};
  textWrapped(texts_(keys::Destination, arguments));
}

FirstRunScreen::PanelInput FirstRunScreen::drawImageForm(bool working) {
  PanelInput input;
  ImGui::BeginDisabled(working);
  ImGui::TextUnformatted(texts_(keys::ImageLabel).c_str());
  const std::string browse = texts_(keys::Browse);
  const ImGuiStyle& style = ImGui::GetStyle();
  const float browseWidth =
      ImGui::CalcTextSize(browse.c_str()).x + (style.FramePadding.x * BrowseButtonPaddings);
  ImGui::SetNextItemWidth(-browseWidth - style.ItemSpacing.x);
  if (std::exchange(focusPath_, false)) {
    ImGui::SetKeyboardFocusHere();
  }
  const bool entered = ImGui::InputText(ImagePathId, path_.data(), path_.size(),
                                        ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::SameLine();
  if (ImGui::Button(browse.c_str())) {
    openFileDialog(*window_, texts_(keys::ImageFilter));
  }
  textDisabled(texts_(keys::DropHint));
  ImGui::Spacing();
  input.install = ImGui::Button(texts_(keys::Install).c_str()) || entered;
  ImGui::SameLine();
  input.leave = ImGui::Button(texts_(keys::Quit).c_str());
  ImGui::EndDisabled();
  if (working) {
    ImGui::SameLine();
    if (ImGui::Button(texts_(keys::Cancel).c_str())) {
      driver_.cancel();
      focusPath_ = true;
    }
  }
  return input;
}

void FirstRunScreen::drawProgress() const {
  const content::DiscInstall* install = driver_.current();
  if (install == nullptr) {
    return;
  }
  switch (install->stage()) {
  case content::DiscInstall::Stage::Identifying:
    ImGui::TextUnformatted(texts_(keys::IdentifyStep).c_str());
    ImGui::ProgressBar(IndeterminateProgressRate * static_cast<float>(ImGui::GetTime()),
                       {FillWidth, AutoHeight});
    break;
  case content::DiscInstall::Stage::Extracting:
    ImGui::TextUnformatted(
        texts_(core::formatMessage(keys::ExtractStepTemplate, install->step())).c_str());
    ImGui::ProgressBar(static_cast<float>(install->percent()) / WholePercent,
                       {FillWidth, AutoHeight});
    break;
  case content::DiscInstall::Stage::Failed:
    if (install->problem() != content::InstallProblem::None) {
      ImGui::PushStyleColor(ImGuiCol_Text, ProblemTextColor);
      textWrapped(problemText(texts_, *install));
      ImGui::PopStyleColor();
    }
    break;
  case content::DiscInstall::Stage::Finished:
    break;
  }
}

void FirstRunScreen::drawFooter(std::string_view hint) const {
  ImGui::SetCursorPosY(ImGui::GetWindowHeight() -
                       (ImGui::GetFrameHeightWithSpacing() * FooterRows));
  ImGui::Separator();
  textDisabled(texts_(hint));
}

void FirstRunScreen::drawLanguageCombo() {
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
      chooseLanguage(choice.code);
    }
  }
  touch::scrollByDragging(ImGui::GetFontSize() * DragScrollEms);
  ImGui::EndCombo();
}

void FirstRunScreen::present() {
  const auto frame = device_->beginFrame();
  if (!frame) {
    platform_->waitForEvents(NoFrameWait);
    return;
  }
  device_->beginRendering(*frame, BackgroundColor);
  ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), frame->commands);
  device_->endRendering(*frame);
  device_->endFrame(*frame);
}

void FirstRunScreen::chooseLanguage(std::string_view code) {
  texts_.load(code);
  settings_.ui.language = std::string{code};
  if (settingsFile_) {
    saveUserSettings(*settingsFile_, settings_);
  }
}

void FirstRunScreen::setPath(std::string_view text) {
  const std::size_t size = std::min(text.size(), path_.size() - 1);
  std::ranges::copy(text.substr(0, size), path_.begin());
  path_.at(size) = '\0';
}

} // namespace dwe::app::first_run
