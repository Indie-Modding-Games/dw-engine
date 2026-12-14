#pragma once

#include <Ui.hpp>

#include <ctime>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::render {
class Renderer;
}

namespace dwe::app {

// The player's screenshot (apps/docs/modules/apps/game.md, «Screenshots»): F8 (or Print Screen)
// saves the next frame as a PNG in the screenshots folder and a small card names the file.
inline constexpr std::string_view ScreenshotAction = "screenshot";
inline constexpr std::string_view ScreenshotNoticeDocument = "screenshot_notice";
// The file's name for the card, or empty when it could not be written.
inline constexpr std::string_view ScreenshotFileSetting = "screenshot.file";
inline constexpr std::string_view ScreenshotsFolderName = "screenshots";
inline constexpr double ScreenshotCardSeconds = 3.0;

// The user's data folder's screenshots, or nothing when the platform has none.
[[nodiscard]] std::optional<std::filesystem::path> screenshotsFolder();

// dwe-YYYYMMDD-HHMMSS.png, and -2, -3... after it when that file is already there.
[[nodiscard]] std::filesystem::path screenshotPath(const std::filesystem::path& folder,
                                                   const std::tm& local);

class ScreenshotTaker {
public:
  explicit ScreenshotTaker(std::optional<std::filesystem::path> folder);

  // Asks the renderer for the next frame; the card waits for it so it is never in the picture.
  void take(render::Renderer& renderer, const std::tm& local);
  // Once per frame: shows the card when the file is written and hides it after a while.
  void update(ui::Ui& ui, double frameSeconds);

private:
  struct Shot {
    bool done = false;
    bool written = false;
    std::string file;
  };

  std::optional<std::filesystem::path> folder_;
  std::shared_ptr<Shot> shot_;
  double cardSeconds_ = 0.0;
};

} // namespace dwe::app
