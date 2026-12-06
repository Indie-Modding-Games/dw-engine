#pragma once

#include <Platform.hpp>
#include <PlatformWindow.hpp>
#include <RhiDevice.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "DiscStep.hpp"
#include "FirstRunLanguage.hpp"
#include "install_driver.hpp"

namespace dwe::app::first_run {

// The first start's screen (apps/docs/guides/beta-linux.md#first-start): the language step on the
// very first start, then the disc step that installs the player's disc image.
class FirstRunScreen {
public:
  FirstRunScreen(platform::Platform& platform, platform::Window& window, rhi::Device& device,
                 const std::optional<std::string>& language);

  // Shows the screen until the disc is installed (its content folder) or the player leaves
  // (nothing).
  [[nodiscard]] core::Result<std::optional<std::filesystem::path>> run();

private:
  [[nodiscard]] bool takeEvents();
  [[nodiscard]] DiscStepInput drawFrame(bool working);
  void present();

  platform::Platform* platform_;
  platform::Window* window_;
  rhi::Device* device_;
  FirstRunLanguage language_;
  InstallDriver driver_;
  DiscStep disc_;
  std::vector<platform::Event> events_;
};

} // namespace dwe::app::first_run
