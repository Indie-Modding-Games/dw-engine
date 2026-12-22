#include "DuelDrive.hpp"

#include <format>
#include <map>
#include <utility>

namespace dwe::dwx::duel_drive {

namespace drv = formats::drv;

core::Result<std::span<const std::byte>> OpenDrive::file(std::string_view path) const {
  const drv::DriveEntry* entry = drv::findDriveEntry(archive, path);
  if (entry == nullptr) {
    return core::fail(std::format("{} has no {}", name, path));
  }
  return drv::driveFileBytes(bytes, *entry);
}

core::Result<formats::exe::MemoryImage> OpenDrive::overlay(std::string_view path,
                                                           std::uint32_t loadAddress) const {
  const auto overlayBytes = file(path);
  if (!overlayBytes) {
    return std::unexpected{overlayBytes.error()};
  }
  return formats::exe::MemoryImage::fromOverlay(*overlayBytes, loadAddress);
}

Extraction OpenDrive::extraction() const {
  Extraction started;
  for (const auto& warning : archive.warnings) {
    started.unknowns.push_back(std::format("{}: {}", name, warning));
  }
  return started;
}

std::string OpenDrive::place(std::string_view path) const {
  return std::format("{}/{}", name, path);
}

core::Result<OpenDrive> openDrive(const Disc& disc, const formats::disc::IsoFile& file) {
  auto bytes = disc.readFile(file.path);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  auto archive = drv::readDriveArchive(*bytes);
  if (!archive) {
    return std::unexpected{archive.error()};
  }
  return OpenDrive{.name = file.path, .bytes = std::move(*bytes), .archive = std::move(*archive)};
}

void listUntaken(Extraction& extraction, const OpenDrive& drive, bool (*taken)(std::string_view)) {
  std::map<std::string, std::size_t> folders;
  for (const drv::DriveEntry& entry : drive.archive.entries) {
    if (entry.folder || taken(entry.path)) {
      continue;
    }
    const auto slash = entry.path.rfind('/');
    folders[slash == std::string::npos ? std::string{"."} : entry.path.substr(0, slash)] += 1;
  }
  for (const auto& [folder, count] : folders) {
    extraction.unknowns.push_back(
        std::format("{}: {} files in {} not extracted yet", drive.name, count, folder));
  }
}

} // namespace dwe::dwx::duel_drive
