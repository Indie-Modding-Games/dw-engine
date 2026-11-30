#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

// "Check files" (Settings > Disc): reads the installed content and says whether it is whole. The
// installer's record (install.yaml) keeps no hashes, but every entry of a .pak archive carries the
// SHA-1 of its bytes, which the archive checks as it reads the entry: so the check opens each pack
// (its header and table of contents) and reads every entry to its last byte.
namespace dwe::app {

enum class ContentVerdict {
  Ok,
  // Nothing installed: no content folder or no base pack in it.
  NotInstalled,
  // A pack does not open (its header or table is wrong) or an entry fails its SHA-1 or size.
  Damaged,
  // The player stopped it.
  Cancelled,
};

struct ContentCheck {
  ContentVerdict verdict = ContentVerdict::Ok;
  // What was wrong, for the player: the pack and the entry. Empty when Ok.
  std::string detail;
  std::size_t packs = 0;
  std::size_t entries = 0;
};

// How far a running check is, read from the screen's thread while the check runs on another.
struct ContentCheckProgress {
  std::atomic<std::size_t> done{0};
  std::atomic<std::size_t> total{0};
  std::atomic<bool> cancel{false};
};

// Checks the content folder: its base pack must be there, and every .pak archive in it must open
// and read whole. A pack kept as a folder (a developer's content) only needs its pack.yaml. Stops
// at the first damaged entry. Slow on a big pack: run it off the screen's thread.
[[nodiscard]] ContentCheck checkInstalledContent(const std::filesystem::path& content,
                                                 ContentCheckProgress& progress);

// The bytes the installed content takes in the user's data folder: the content folder, a stopped
// install's partial folder and the disc image staged for the install (what "Delete installed
// content" removes). The saves and settings are not counted.
[[nodiscard]] std::uintmax_t installedContentBytes(const std::filesystem::path& userData);

} // namespace dwe::app
