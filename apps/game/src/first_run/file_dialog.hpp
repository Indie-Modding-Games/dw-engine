#pragma once

#include <PlatformWindow.hpp>

#include <memory>
#include <optional>
#include <string>

namespace dwe::app::first_run {

struct PickedFile;

// The system's open-file dialog. It may answer on another thread, and after its owner is gone, so
// each open request keeps the picked file's slot alive until the dialog calls back.
class FileDialog {
public:
  FileDialog();

  void open(platform::Window& window, const std::string& imageFilter);
  [[nodiscard]] std::optional<std::string> takePicked();

private:
  std::shared_ptr<PickedFile> picked_;
};

} // namespace dwe::app::first_run
