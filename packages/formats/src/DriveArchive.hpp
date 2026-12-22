#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The drive archives of the card game's disc (*.DRV): one file holding a tree of folders and files,
// each folder a run of 32-byte entries that ends at a key of zero (apps/docs/formats/drive.md).
namespace dwe::formats::drv {

inline constexpr std::size_t DriveSectorSize = 0x800;
inline constexpr std::size_t DriveEntrySize = 32;
// The key of an entry that is a folder; a file's key is 0x01 plus its 3-letter extension.
inline constexpr std::uint32_t DriveFolderKey = 0x80;

// One entry of a drive, with the path of the folders above it.
struct DriveEntry {
  // "CARD/LC000.TIM": the folders and the name with '/' between them, then the extension from the
  // key. A byte that is not printable ASCII is written as %XX.
  std::string path;
  std::uint32_t key = 0;
  // Where the entry starts, in sectors from the start of the drive.
  std::uint32_t sector = 0;
  std::uint32_t size = 0;
  std::uint32_t stamp = 0;
  bool folder = false;
};

// Every entry of a drive in the order its folders list them, each folder followed by what it
// holds, and what was odd about it (a folder listed twice, an entry past the drive's end).
struct DriveArchive {
  std::vector<DriveEntry> entries;
  std::vector<std::string> warnings;
};

// The extension a file key spells: 0x44444301 is "CDD". Empty for a folder or a key without one.
std::string driveKeyExtension(std::uint32_t key);

// Reads the folders of a drive from its root, the first sector. Fails when the drive is not one:
// shorter than a sector or with no entry in its root.
core::Result<DriveArchive> readDriveArchive(std::span<const std::byte> drive);

// The first entry with exactly this path, or nullptr. A drive may list a name twice (one copy
// under a garbled name); the original opens the first match, so this does too.
const DriveEntry* findDriveEntry(const DriveArchive& archive, std::string_view path);

// The bytes of a file entry, or why they are not in the drive.
core::Result<std::span<const std::byte>> driveFileBytes(std::span<const std::byte> drive,
                                                        const DriveEntry& entry);

} // namespace dwe::formats::drv
