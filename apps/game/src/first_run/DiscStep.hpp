#pragma once

#include <PlatformWindow.hpp>

#include <array>
#include <filesystem>
#include <string_view>

#include "file_dialog.hpp"
#include "first_run_constants.hpp"
#include "install_driver.hpp"
#include "texts.hpp"

namespace dwe::app::first_run {

// What the player asked for on the disc step this frame.
struct DiscStepInput {
  bool install = false;
  bool leave = false;
};

// The disc step: the image's path (typed, dropped or picked), the install and its progress.
class DiscStep {
public:
  DiscStep(platform::Window& window, InstallDriver& driver);

  [[nodiscard]] DiscStepInput draw(const Texts& texts, bool working);
  void setPath(std::string_view text);
  void takePicked();
  void focusPath() { focusPath_ = true; }
  [[nodiscard]] std::filesystem::path typed() const;

private:
  void drawDestination(const Texts& texts) const;
  [[nodiscard]] DiscStepInput drawImageForm(const Texts& texts, bool working);
  void drawProgress(const Texts& texts) const;

  platform::Window* window_;
  InstallDriver* driver_;
  FileDialog dialog_;
  std::array<char, PathCapacity> path_{};
  bool focusPath_ = true;
};

} // namespace dwe::app::first_run
