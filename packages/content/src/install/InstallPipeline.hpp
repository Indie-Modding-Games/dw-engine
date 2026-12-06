#pragma once

#include <DiscInstall.hpp>

#include <filesystem>
#include <span>
#include <string>

#include "install/DwxRun.hpp"

namespace dwe::content {

// The disc image an install reads, the content folder the packs go to and the partial folder
// they are made in.
struct InstallFolders {
  std::filesystem::path image;
  std::filesystem::path content;
  std::filesystem::path partial;
};

// The steps of a DiscInstall: dwx identify, dwx extract, dwx cook-pak, then the packs move into
// place. Each step starts the next when its dwx run ends.
class InstallPipeline {
public:
  InstallPipeline(InstallFolders folders, std::filesystem::path dwx);
  InstallPipeline(const InstallPipeline&) = delete;
  InstallPipeline& operator=(const InstallPipeline&) = delete;
  ~InstallPipeline();

  // Checks the image and starts dwx identify.
  void identify();
  void update();
  void cancel();
  void fail(InstallProblem problem, std::string detail);
  [[nodiscard]] const InstallStatus& status() const { return status_; }
  [[nodiscard]] const InstallFolders& folders() const { return folders_; }

private:
  void finishIdentify(int exitCode);
  void startExtraction();
  void finishExtraction(int exitCode);
  void startCooking();
  void finishCooking(int exitCode);
  void startDwx(std::span<const std::string> arguments);
  void removePartial();

  InstallFolders folders_;
  DwxRun dwx_;
  InstallStatus status_;
};

} // namespace dwe::content
