#pragma once

#include <dwe/content/disc_install.hpp>
#include <dwe/core/error.hpp>

#include <filesystem>
#include <optional>
#include <string>

namespace dwe::app::first_run {

// Runs the install of the player's disc for the screen: where it goes, the dwx that reads it, and
// the install under way, which update() moves on without waiting.
class InstallDriver {
public:
  InstallDriver();

  // Starts installing the image; an install that cannot start fails at once with its problem.
  void begin(const std::filesystem::path& image);
  // Stops the install under way and removes what it wrote.
  void cancel();
  // Moves the install on; the content folder it installed once it finished.
  [[nodiscard]] std::optional<std::filesystem::path> poll();
  // Drops a failed install, so a new image starts afresh.
  void forgetFailure();

  // Whether dwx is identifying or extracting the image.
  [[nodiscard]] bool working() const;
  // The install under way or failed, if any.
  [[nodiscard]] const content::DiscInstall* current() const;
  // The folder the install writes, when there is a user data folder.
  [[nodiscard]] std::optional<std::filesystem::path> destination() const;
  // Whether this reads the disc again for a game of another extractor version.
  [[nodiscard]] bool updating() const { return updating_; }
  // The image the outdated install was read from, if it named one.
  [[nodiscard]] const std::optional<std::filesystem::path>& previousImage() const {
    return previousImage_;
  }

private:
  [[nodiscard]] content::DiscInstall start(const std::filesystem::path& image) const;

  core::Result<std::filesystem::path> userData_;
  std::optional<std::filesystem::path> dwx_;
  std::string noTool_;
  bool updating_ = false;
  std::optional<std::filesystem::path> previousImage_;
  std::optional<content::DiscInstall> install_;
};

} // namespace dwe::app::first_run
