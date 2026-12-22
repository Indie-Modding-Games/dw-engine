#include <DriveArchive.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "DuelFixtures.hpp"

using dwe::formats::drv::driveFileBytes;
using dwe::formats::drv::DriveFolderKey;
using dwe::formats::drv::driveKeyExtension;
using dwe::formats::drv::DriveSectorSize;
using dwe::formats::drv::findDriveEntry;
using dwe::formats::drv::readDriveArchive;

namespace {

constexpr std::uint32_t CddKey = 0x44444301;
constexpr std::uint32_t TimKey = 0x4D495401;

// A drive built sector by sector: each folder is a run of 32-byte entries ending at a zero key.
class DriveBuilder {
public:
  explicit DriveBuilder(std::size_t sectors) : bytes_(sectors * DriveSectorSize) {}

  void entry(std::size_t folderSector, std::size_t index, std::uint32_t key, std::uint32_t sector,
             std::uint32_t size, std::string_view name) {
    const std::size_t at = (folderSector * DriveSectorSize) + (index * 32);
    put32(at, key);
    put32(at + 4, sector);
    put32(at + 8, size);
    put32(at + 12, 0x3A3F2F28);
    for (std::size_t i = 0; i < name.size() && i < 16; ++i) {
      bytes_[at + 16 + i] = static_cast<std::byte>(name[i]);
    }
  }

  void fill(std::size_t sector, std::size_t size, std::byte value) {
    for (std::size_t i = 0; i < size; ++i) {
      bytes_[(sector * DriveSectorSize) + i] = value;
    }
  }

  [[nodiscard]] std::span<const std::byte> bytes() const { return bytes_; }

private:
  void put32(std::size_t at, std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
      bytes_[at + i] = static_cast<std::byte>((value >> (8 * i)) & 0xFFU);
    }
  }

  std::vector<std::byte> bytes_;
};

} // namespace

TEST_CASE("a drive key spells its file's extension") {
  CHECK(driveKeyExtension(CddKey) == "CDD");
  CHECK(driveKeyExtension(TimKey) == "TIM");
  CHECK(driveKeyExtension(DriveFolderKey).empty());
}

TEST_CASE("a drive lists its folders and files, and the first exact name wins") {
  DriveBuilder drive{8};
  drive.entry(0, 0, DriveFolderKey, 1, 0, "CARD");
  drive.entry(0, 1, CddKey, 5, 100, "TABLE");
  // A second copy under a name that is not ASCII, as the card disc has.
  drive.entry(0, 2, CddKey, 6, 50, "\x83R TABLE");
  drive.entry(0, 3, CddKey, 7, 10, "TABLE");
  drive.entry(1, 0, TimKey, 3, 20, "LC000");
  drive.entry(1, 1, TimKey, 4, 20, "LC001");
  drive.fill(5, 100, std::byte{0xAA});
  drive.fill(7, 10, std::byte{0xBB});

  const auto archive = readDriveArchive(drive.bytes());
  REQUIRE(archive.has_value());
  REQUIRE(archive->entries.size() == 6);
  CHECK(archive->entries[0].path == "CARD");
  CHECK(archive->entries[0].folder);
  CHECK(archive->entries[1].path == "CARD/LC000.TIM");
  CHECK(archive->entries[2].path == "CARD/LC001.TIM");
  CHECK(archive->entries[4].path == "%83R%20TABLE.CDD");

  const auto* table = findDriveEntry(*archive, "TABLE.CDD");
  REQUIRE(table != nullptr);
  CHECK(table->sector == 5);
  const auto bytes = driveFileBytes(drive.bytes(), *table);
  REQUIRE(bytes.has_value());
  CHECK(bytes->size() == 100);
  CHECK(bytes->front() == std::byte{0xAA});
  CHECK(findDriveEntry(*archive, "MISSING.CDD") == nullptr);
  CHECK_FALSE(driveFileBytes(drive.bytes(), archive->entries[0]).has_value());
}

TEST_CASE("a folder longer than one sector is read to its end marker") {
  DriveBuilder drive{4};
  drive.entry(0, 0, DriveFolderKey, 1, 0, "MANY");
  constexpr std::size_t Count = 70;
  for (std::size_t i = 0; i < Count; ++i) {
    drive.entry(1, i, TimKey, 3, 4, "F");
  }
  const auto archive = readDriveArchive(drive.bytes());
  REQUIRE(archive.has_value());
  CHECK(archive->entries.size() == Count + 1);
}

TEST_CASE("a folder that lists itself is read once and reported") {
  DriveBuilder drive{2};
  drive.entry(0, 0, DriveFolderKey, 0, 0, "SELF");
  const auto archive = readDriveArchive(drive.bytes());
  REQUIRE(archive.has_value());
  CHECK(archive->entries.size() == 1);
  CHECK_FALSE(archive->warnings.empty());
}

TEST_CASE("a file past the drive's end is reported and cannot be read") {
  DriveBuilder drive{1};
  drive.entry(0, 0, CddKey, 9, 100, "FAR");
  const auto archive = readDriveArchive(drive.bytes());
  REQUIRE(archive.has_value());
  CHECK(archive->warnings.size() == 1);
  CHECK_FALSE(driveFileBytes(drive.bytes(), archive->entries[0]).has_value());
}

TEST_CASE("something too short or empty is not a drive") {
  const std::vector<std::byte> short_(100);
  CHECK_FALSE(readDriveArchive(short_).has_value());
  const std::vector<std::byte> empty(DriveSectorSize);
  CHECK_FALSE(readDriveArchive(empty).has_value());
}

TEST_CASE("a drive built from paths reads back with the same paths and bytes") {
  dwe::formats::duel::test::DriveImage image;
  image.addFile("CARD/LC000.TIM", std::vector<std::byte>(3000, std::byte{0x11}));
  image.addFile("CARD2.CDD", std::vector<std::byte>(10, std::byte{0x22}));
  const std::vector<std::byte> drive = image.build();
  const auto archive = readDriveArchive(drive);
  REQUIRE(archive.has_value());
  CHECK(archive->warnings.empty());
  const auto* art = findDriveEntry(*archive, "CARD/LC000.TIM");
  REQUIRE(art != nullptr);
  const auto bytes = driveFileBytes(drive, *art);
  REQUIRE(bytes.has_value());
  CHECK(bytes->size() == 3000);
  CHECK(findDriveEntry(*archive, "CARD2.CDD") != nullptr);
}
