#include "install_driver.hpp"

#include <dwe/content/dev_disc.hpp>
#include <dwe/content/picked_image.hpp>
#include <dwe/content/user_data.hpp>
#include <dwe/platform/platform.hpp>
#include <dwe/platform/process.hpp>

#include <utility>

namespace dwe::app::first_run {
namespace {

content::InstallProblem installProblem(content::PickedImageProblem problem) {
  switch (problem) {
  case content::PickedImageProblem::CueNeedsBin:
    return content::InstallProblem::CueNeedsBin;
  case content::PickedImageProblem::CannotStage:
    break;
  }
  return content::InstallProblem::CannotRead;
}

} // namespace

InstallDriver::InstallDriver()
    : userData_{
          platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication)} {
  if (const auto folder = platform::executableFolder(); folder) {
    if (auto found = content::findDwx(content::dwxCandidates(*folder)); found) {
      dwx_ = std::move(*found);
    } else {
      noTool_ = found.error().message;
    }
  } else {
    noTool_ = folder.error().message;
  }
  if (!userData_) {
    return;
  }
  const std::filesystem::path installed = *userData_ / content::InstalledContentFolderName;
  updating_ = content::installIsOutdated(installed);
  if (!updating_) {
    return;
  }
  if (const auto record = content::readInstallRecord(installed); record && !record->image.empty()) {
    previousImage_ = record->image;
  }
}

void InstallDriver::begin(const std::filesystem::path& image) {
  install_ = start(image);
}

content::DiscInstall InstallDriver::start(const std::filesystem::path& image) const {
  if (!userData_) {
    return content::DiscInstall::failed(content::InstallProblem::NoTool, userData_.error().message);
  }
  if (!dwx_) {
    return content::DiscInstall::failed(content::InstallProblem::NoTool, noTool_);
  }
  const auto staged =
      content::stagePickedImage(image, *userData_ / content::StagedImagesFolderName);
  if (!staged) {
    return content::DiscInstall::failed(installProblem(staged.error().problem),
                                        staged.error().message);
  }
  return content::DiscInstall::start(*staged, *userData_, *dwx_);
}

void InstallDriver::cancel() {
  if (install_) {
    install_->cancel();
  }
  install_.reset();
}

std::optional<std::filesystem::path> InstallDriver::poll() {
  if (!install_) {
    return std::nullopt;
  }
  install_->update();
  if (install_->stage() != content::DiscInstall::Stage::Finished) {
    return std::nullopt;
  }
  return install_->contentFolder();
}

void InstallDriver::forgetFailure() {
  if (install_ && install_->stage() == content::DiscInstall::Stage::Failed) {
    install_.reset();
  }
}

bool InstallDriver::working() const {
  return install_ && (install_->stage() == content::DiscInstall::Stage::Identifying ||
                      install_->stage() == content::DiscInstall::Stage::Extracting);
}

const content::DiscInstall* InstallDriver::current() const {
  return install_ ? &*install_ : nullptr;
}

std::optional<std::filesystem::path> InstallDriver::destination() const {
  if (!userData_) {
    return std::nullopt;
  }
  return *userData_ / content::InstalledContentFolderName;
}

} // namespace dwe::app::first_run
