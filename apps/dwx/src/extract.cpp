#include <DiscBoot.hpp>
#include <DiscFileTable.hpp>
#include <DiscImage.hpp>
#include <DiscIso9660.hpp>
#include <DiscKnownReleases.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <format>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "dwx.hpp"

namespace dwe::dwx {

namespace {

using formats::disc::IsoFile;

// How a listed file is reached by the original.
enum class TableState : std::uint8_t {
  Listed,    // on the volume and in the executable's table
  Unlisted,  // on the volume only
  TableOnly, // in the table only: the directories hide it
  Unknown,   // the version is unknown, so there is no table to compare with
};

struct ListedFile {
  IsoFile file;
  TableState state;
};

std::string_view tableStateName(TableState state) {
  switch (state) {
  case TableState::Listed:
    return "yes";
  case TableState::Unlisted:
    return "no";
  case TableState::TableOnly:
    return "hidden";
  case TableState::Unknown:
    return "-";
  }
  return "?";
}

std::string_view layoutName(formats::disc::SectorLayout layout) {
  return layout == formats::disc::SectorLayout::Raw ? "raw 2352-byte sectors" : "2048-byte sectors";
}

bool isPathSearched(const IsoFile& file) {
  return std::ranges::find(formats::disc::pathSearchedFiles(), std::string_view{file.path}) !=
         formats::disc::pathSearchedFiles().end();
}

void reportImageDigest(const formats::disc::DiscImage& image) {
  const auto digest = hashFile(image.dataFile());
  if (!digest) {
    std::println("Image SHA-1: {}", digest.error().message);
    return;
  }
  const auto release = formats::disc::findKnownRelease(*digest);
  std::println("Image SHA-1: {} ({})", core::toHex(*digest),
               release ? release->description : std::string_view{"not a known image"});
}

// What the listing shows of a disc: its files with how the original reaches them, and how the
// executable's table disagrees with the volume.
struct DiscListing {
  std::vector<ListedFile> files;
  std::vector<std::string> mismatches;
  std::vector<std::string> aliases;
};

// The volume's files next to the executable's file table, when the version has one.
core::Result<DiscListing>
compareWithTable(std::span<const std::byte> executable,
                 const std::optional<formats::disc::FileTableLocation>& location,
                 std::span<const IsoFile> volumeFiles) {
  DiscListing listing;
  if (!location) {
    for (const auto& file : volumeFiles) {
      listing.files.push_back({.file = file, .state = TableState::Unknown});
    }
    return listing;
  }
  const auto table = formats::disc::readFileTable(executable, *location);
  if (!table) {
    return core::fail(std::format("file table: {}", table.error().message));
  }
  std::println("File table: {} entries at {:#010x}", table->size(), location->address);
  const auto check = formats::disc::checkFileTable(*table, volumeFiles);
  for (std::size_t i = 0; i < volumeFiles.size(); ++i) {
    listing.files.push_back(
        {.file = volumeFiles[i],
         .state = check.inTable[i] ? TableState::Listed : TableState::Unlisted});
  }
  for (const auto& entry : check.tableOnly) {
    listing.files.push_back({.file = {.path = entry.filename,
                                      .lba = static_cast<std::uint32_t>(entry.sector),
                                      .size = static_cast<std::uint32_t>(entry.size)},
                             .state = TableState::TableOnly});
  }
  listing.mismatches = check.mismatches;
  listing.aliases = check.aliases;
  return listing;
}

// Prints each file in disc order, which is also the order of the table, with its digest.
core::Result<void> printFiles(formats::disc::DiscImage& image, std::vector<ListedFile>& files) {
  std::ranges::sort(
      files, {}, [](const ListedFile& entry) { return std::tie(entry.file.lba, entry.file.path); });
  std::println();
  std::println("{:>8} {:>10}  {:<40}  {:<6}  {}", "LBA", "SIZE", "SHA-1", "TABLE", "PATH");
  for (const auto& entry : files) {
    if (std::uint64_t{entry.file.lba} + formats::disc::sectorSpan(entry.file) >
        image.sectorCount()) {
      return core::fail(
          std::format("{} at sector {} lies outside the image", entry.file.path, entry.file.lba));
    }
    const auto digest = formats::disc::hashIsoFile(image, entry.file);
    if (!digest) {
      return std::unexpected{digest.error()};
    }
    std::println("{:>8} {:>10}  {}  {:<6}  {}", entry.file.lba, entry.file.size,
                 core::toHex(*digest), tableStateName(entry.state), entry.file.path);
  }
  return {};
}

// Prints how the files are reached: through the table, by path, or hidden from the directories.
int printTableSummary(const DiscListing& listing, std::size_t volumeFiles, bool hasTable) {
  const auto count = [&](TableState state) {
    return std::ranges::count(listing.files, state, &ListedFile::state);
  };
  std::println();
  std::println("Files: {} ({} on the volume, {} hidden from the directories)", listing.files.size(),
               volumeFiles, count(TableState::TableOnly));
  if (!hasTable) {
    std::println("No file table to compare with: the version is unknown.");
    return ExitUnknown;
  }
  std::println("In the executable's table: {}; on the volume only: {}", count(TableState::Listed),
               count(TableState::Unlisted));
  for (const auto& entry : listing.files) {
    if (entry.state == TableState::Unlisted) {
      std::println("  outside the table: {}{}", entry.file.path,
                   isPathSearched(entry.file) ? " (opened by path, per the decomp)" : "");
    }
  }
  const auto searched = std::ranges::count_if(
      listing.files, [](const ListedFile& entry) { return isPathSearched(entry.file); });
  const auto searchedInTable = std::ranges::count_if(listing.files, [](const ListedFile& entry) {
    return isPathSearched(entry.file) && entry.state == TableState::Listed;
  });
  std::println(
      "Opened by path in the original (per the decomp): {} of {} on the disc, {} of them also in the table",
      searched, formats::disc::pathSearchedFiles().size(), searchedInTable);
  for (const auto& alias : listing.aliases) {
    std::println("  table alias: {}", alias);
  }
  std::println("Mismatches with the table: {}", listing.mismatches.size());
  for (const auto& mismatch : listing.mismatches) {
    std::println("  {}", mismatch);
  }
  return listing.mismatches.empty() ? ExitOk : ExitUnknown;
}

// The boot executable's bytes and the release they belong to, if a known one.
struct BootExecutable {
  std::vector<std::byte> bytes;
  std::optional<formats::disc::KnownRelease> release;
};

// Reads the boot executable and prints its digest and release.
core::Result<BootExecutable> readExecutable(formats::disc::DiscImage& image,
                                            const formats::disc::IsoVolume& volume) {
  const auto executable = formats::disc::findBootExecutable(image, volume);
  if (!executable) {
    return std::unexpected{executable.error()};
  }
  auto bytes = formats::disc::readIsoFile(image, *executable);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  const auto digest = core::sha1(*bytes);
  auto release = formats::disc::findKnownRelease(digest);
  std::println("Executable: {} {} ({})", executable->path, core::toHex(digest),
               release ? std::format("{}, version {}", release->description, release->version)
                       : std::string{"not a known release"});
  return BootExecutable{.bytes = std::move(*bytes), .release = std::move(release)};
}

// What listing a disc's volume found.
struct VolumeListing {
  DiscListing listing;
  std::size_t volumeFiles = 0;
  bool hasTable = false;
};

// Reads the volume and the executable's table and prints every file.
core::Result<VolumeListing> listVolume(formats::disc::DiscImage& image) {
  const auto volume = formats::disc::readIsoVolume(image);
  if (!volume) {
    return std::unexpected{volume.error()};
  }
  std::println("Volume: {}, {} files", volume->volumeId, volume->files.size());
  const auto executable = readExecutable(image, *volume);
  if (!executable) {
    return std::unexpected{executable.error()};
  }
  // Only the first game's executables have the file table this listing checks against.
  const auto location =
      executable->release && executable->release->game == formats::disc::ReleaseGame::Base
          ? formats::disc::findFileTableLocation(executable->release->version)
          : std::nullopt;
  auto listing = compareWithTable(executable->bytes, location, volume->files);
  if (!listing) {
    return std::unexpected{listing.error()};
  }
  if (auto printed = printFiles(image, listing->files); !printed) {
    return std::unexpected{printed.error()};
  }
  return VolumeListing{.listing = std::move(*listing),
                       .volumeFiles = volume->files.size(),
                       .hasTable = location.has_value()};
}

} // namespace

int listDisc(const std::filesystem::path& path, bool verifyImage) {
  auto image = formats::disc::DiscImage::open(path);
  if (!image) {
    std::println(stderr, "dwx: {}", image.error().message);
    return ExitFailed;
  }
  std::println("Image: {} ({}, {} sectors)", image->dataFile().string(),
               layoutName(image->layout()), image->sectorCount());
  if (verifyImage) {
    reportImageDigest(*image);
  }
  const auto listed = listVolume(*image);
  if (!listed) {
    std::println(stderr, "dwx: {}", listed.error().message);
    return ExitFailed;
  }
  return printTableSummary(listed->listing, listed->volumeFiles, listed->hasTable);
}

} // namespace dwe::dwx
