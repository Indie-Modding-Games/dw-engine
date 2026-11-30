#pragma once

#include <dwe/core/error.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string_view>

// The backup of the player's saves (Settings > Disc): the saves folder written to one .zip and read
// back from one. Only the saves go in it, never the settings. The system's file dialog and the copy
// to and from the address it picks are the platform's (android_bridge.hpp); this is the format and
// the folder swaps, plain functions on files.
namespace dwe::app {

// The most files a backup may hold, so a wrong .zip picked by mistake is refused before it is used.
inline constexpr std::size_t MaxBackupFiles = 400;

// Writes every file under `saves` (subfolders too) to a .zip at `archive`, each stored as it is
// (no compression: saves are a few KB), with '/' between folders in its name. Gives how many files
// went in. A missing or empty folder is an error ("nothing to back up"), never an empty archive.
core::Result<std::size_t> writeSavesBackup(const std::filesystem::path& saves,
                                           const std::filesystem::path& archive);

// What a backup holds, read and checked whole (every file expanded and its CRC-32 compared) before
// anything is replaced.
struct SavesBackupInfo {
  std::size_t files = 0;
  std::uint64_t bytes = 0;
};
core::Result<SavesBackupInfo> inspectSavesBackup(const std::filesystem::path& archive);

// Replaces the saves folder with the backup's files. The backup is checked first; its files are
// written to a folder beside `saves`, and only then is the current folder moved, whole, to
// "<saves>.bak-<stamp>" (never deleted) and the new one moved in its place, so a failure leaves the
// current saves where they are. `stamp` makes the copy's name (the caller gives the date and time).
// Gives the folder the old saves went to, or an empty path when there were none.
core::Result<std::filesystem::path> restoreSavesBackup(const std::filesystem::path& archive,
                                                       const std::filesystem::path& saves,
                                                       std::string_view stamp);

} // namespace dwe::app
