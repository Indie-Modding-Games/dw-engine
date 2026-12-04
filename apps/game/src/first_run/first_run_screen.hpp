#pragma once

#include <dwe/platform/platform.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/rhi/device.hpp>

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/settings/UserSettings.hpp"
#include "first_run_constants.hpp"
#include "install_driver.hpp"
#include "language_choice.hpp"
#include "texts.hpp"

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
  struct PanelInput {
    bool install = false;
    bool leave = false;
  };

  [[nodiscard]] bool takeEvents();
  [[nodiscard]] PanelInput drawFrame(bool working);
  static void beginPanel();
  void drawLanguageStep();
  [[nodiscard]] PanelInput drawDiscStep(bool working);
  void drawHeader(std::string_view title, std::string_view intro) const;
  void drawDestination() const;
  [[nodiscard]] PanelInput drawImageForm(bool working);
  void drawProgress() const;
  void drawFooter(std::string_view hint) const;
  void drawLanguageCombo();
  void present();
  void chooseLanguage(std::string_view code);
  void setPath(std::string_view text);

  platform::Platform* platform_;
  platform::Window* window_;
  rhi::Device* device_;
  std::optional<std::filesystem::path> settingsFile_;
  UserSettings settings_;
  std::vector<LanguageChoice> choices_;
  Texts texts_;
  InstallDriver driver_;
  std::array<char, PathCapacity> path_{};
  std::vector<platform::Event> events_;
  bool choosingLanguage_ = false;
  bool focusLanguage_ = true;
  bool focusPath_ = true;
};

} // namespace dwe::app::first_run
