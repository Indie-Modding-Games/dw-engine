#include <ByteReader.hpp>
#include <DriveArchive.hpp>

#include <algorithm>
#include <format>
#include <set>
#include <utility>

namespace dwe::formats::drv {

namespace {

constexpr std::size_t NameOffset = 16;
constexpr std::size_t NameSize = 16;
constexpr std::uint32_t FileKeyTag = 0x01;
// The deepest folder the reader follows, so a folder that lists itself cannot loop.
constexpr std::size_t MaxDepth = 8;

bool printable(char c) {
  return c > ' ' && c < 0x7F && c != '%' && c != '/';
}

std::string entryName(std::span<const std::byte> raw) {
  std::string name;
  for (const std::byte value : raw) {
    const auto c = static_cast<char>(value);
    if (c == '\0') {
      break;
    }
    if (printable(c)) {
      name.push_back(c);
    } else {
      name += std::format("%{:02X}", static_cast<unsigned>(value));
    }
  }
  return name;
}

struct Walk {
  std::span<const std::byte> drive;
  DriveArchive& archive;
  std::set<std::uint32_t> visited;
};

void readFolder(Walk& walk, std::uint32_t sector, const std::string& prefix, std::size_t depth) {
  const ByteReader reader{walk.drive};
  if (!walk.visited.insert(sector).second) {
    walk.archive.warnings.push_back(
        std::format("the folder at sector {} is listed more than once", sector));
    return;
  }
  for (std::size_t offset = std::size_t{sector} * DriveSectorSize;
       reader.contains(offset, DriveEntrySize); offset += DriveEntrySize) {
    const std::uint32_t key = *reader.u32(offset);
    if (key == 0) {
      return;
    }
    DriveEntry entry{.path = prefix + entryName(*reader.bytes(offset + NameOffset, NameSize)),
                     .key = key,
                     .sector = *reader.u32(offset + 4),
                     .size = *reader.u32(offset + 8),
                     .stamp = *reader.u32(offset + 12),
                     .folder = key == DriveFolderKey};
    if (const std::string extension = driveKeyExtension(key); !extension.empty()) {
      entry.path += "." + extension;
    }
    const std::uint32_t child = entry.sector;
    const std::string childPrefix = entry.path + "/";
    const bool folder = entry.folder;
    walk.archive.entries.push_back(std::move(entry));
    if (folder && depth < MaxDepth) {
      readFolder(walk, child, childPrefix, depth + 1);
    } else if (folder) {
      walk.archive.warnings.push_back(
          std::format("{} is nested deeper than {} folders; not read", childPrefix, MaxDepth));
    }
  }
}

} // namespace

std::string driveKeyExtension(std::uint32_t key) {
  if ((key & 0xFFU) != FileKeyTag) {
    return {};
  }
  std::string extension;
  for (unsigned shift = 8; shift < 32; shift += 8) {
    const auto c = static_cast<char>((key >> shift) & 0xFFU);
    if (!printable(c)) {
      return {};
    }
    extension.push_back(c);
  }
  return extension;
}

core::Result<DriveArchive> readDriveArchive(std::span<const std::byte> drive) {
  if (drive.size() < DriveSectorSize) {
    return core::fail(
        std::format("a drive holds at least one sector; this one has {} bytes", drive.size()));
  }
  DriveArchive archive;
  Walk walk{.drive = drive, .archive = archive, .visited = {}};
  readFolder(walk, 0, {}, 0);
  if (archive.entries.empty()) {
    return core::fail("the drive's root folder is empty");
  }
  for (const DriveEntry& entry : archive.entries) {
    if (!entry.folder &&
        (std::size_t{entry.sector} * DriveSectorSize) + entry.size > drive.size()) {
      archive.warnings.push_back(std::format("{} ends past the drive", entry.path));
    }
  }
  return archive;
}

const DriveEntry* findDriveEntry(const DriveArchive& archive, std::string_view path) {
  const auto found = std::ranges::find(archive.entries, path, &DriveEntry::path);
  return found == archive.entries.end() ? nullptr : &*found;
}

core::Result<std::span<const std::byte>> driveFileBytes(std::span<const std::byte> drive,
                                                        const DriveEntry& entry) {
  if (entry.folder) {
    return core::fail(std::format("{} is a folder", entry.path));
  }
  const auto bytes =
      ByteReader{drive}.bytes(std::size_t{entry.sector} * DriveSectorSize, entry.size);
  if (!bytes) {
    return core::fail(std::format("{} ends past the drive", entry.path));
  }
  return *bytes;
}

} // namespace dwe::formats::drv
