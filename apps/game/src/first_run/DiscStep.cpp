#include "DiscStep.hpp"

#include <CoreMessage.hpp>
#include <FileSystem.hpp>

#include <imgui.h>

#include <algorithm>
#include <utility>

#include "FirstRunPanel.hpp"
#include "first_run_text_keys.hpp"
#include "problem_text.hpp"
#include "typed_path.hpp"

namespace dwe::app::first_run {

DiscStep::DiscStep(platform::Window& window, InstallDriver& driver)
    : window_{&window}, driver_{&driver} {
  if (const auto& image = driver_->previousImage()) {
    setPath(assets::pathText(*image));
  }
}

DiscStepInput DiscStep::draw(const Texts& texts, bool working) {
  const bool updating = driver_->updating();
  drawHeader(texts, updating ? keys::UpdateTitle : keys::Title,
             updating ? keys::UpdateIntro : keys::Intro);
  textWrapped(texts(keys::Space));
  drawDestination(texts);
  ImGui::Spacing();
  ImGui::Separator();
  ImGui::Spacing();
  const DiscStepInput input = drawImageForm(texts, working);
  ImGui::Spacing();
  drawProgress(texts);
  drawFooter(texts, keys::Keys);
  return input;
}

void DiscStep::setPath(std::string_view text) {
  const std::size_t size = std::min(text.size(), path_.size() - 1);
  std::ranges::copy(text.substr(0, size), path_.begin());
  path_.at(size) = '\0';
}

void DiscStep::takePicked() {
  if (const auto picked = dialog_.takePicked()) {
    setPath(*picked);
    driver_->forgetFailure();
  }
}

std::filesystem::path DiscStep::typed() const {
  return typedPath(path_.data());
}

void DiscStep::drawDestination(const Texts& texts) const {
  const auto destination = driver_->destination();
  if (!destination) {
    return;
  }
  const std::array arguments{localization::TextArgument{.name = keys::FolderArgument,
                                                        .value = assets::pathText(*destination)}};
  textWrapped(texts(keys::Destination, arguments));
}

DiscStepInput DiscStep::drawImageForm(const Texts& texts, bool working) {
  DiscStepInput input;
  ImGui::BeginDisabled(working);
  ImGui::TextUnformatted(texts(keys::ImageLabel).c_str());
  const std::string browse = texts(keys::Browse);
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
    dialog_.open(*window_, texts(keys::ImageFilter));
  }
  textDisabled(texts(keys::DropHint));
  ImGui::Spacing();
  input.install = ImGui::Button(texts(keys::Install).c_str()) || entered;
  ImGui::SameLine();
  input.leave = ImGui::Button(texts(keys::Quit).c_str());
  ImGui::EndDisabled();
  if (working) {
    ImGui::SameLine();
    if (ImGui::Button(texts(keys::Cancel).c_str())) {
      driver_->cancel();
      focusPath_ = true;
    }
  }
  return input;
}

void DiscStep::drawProgress(const Texts& texts) const {
  const content::DiscInstall* install = driver_->current();
  if (install == nullptr) {
    return;
  }
  switch (install->stage()) {
  case content::DiscInstall::Stage::Identifying:
    ImGui::TextUnformatted(texts(keys::IdentifyStep).c_str());
    ImGui::ProgressBar(IndeterminateProgressRate * static_cast<float>(ImGui::GetTime()),
                       {FillWidth, AutoHeight});
    break;
  case content::DiscInstall::Stage::Extracting:
    ImGui::TextUnformatted(
        texts(core::formatMessage(keys::ExtractStepTemplate, install->step())).c_str());
    ImGui::ProgressBar(static_cast<float>(install->percent()) / WholePercent,
                       {FillWidth, AutoHeight});
    break;
  case content::DiscInstall::Stage::Failed:
    if (install->problem() != content::InstallProblem::None) {
      ImGui::PushStyleColor(ImGuiCol_Text, ProblemTextColor);
      textWrapped(problemText(texts, *install));
      ImGui::PopStyleColor();
    }
    break;
  case content::DiscInstall::Stage::Finished:
    break;
  }
}

} // namespace dwe::app::first_run
