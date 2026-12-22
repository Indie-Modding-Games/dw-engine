#pragma once

#include <DriveArchive.hpp>
#include <DuelCards.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Made-up card game files for the tests: a little-endian buffer, a card table of one card of each
// kind, a deck table and a drive that holds files by path.
namespace dwe::formats::duel::test {

class Bytes {
public:
  explicit Bytes(std::size_t size) : bytes_(size) {}

  void u8(std::size_t at, std::uint8_t value) { bytes_.at(at) = static_cast<std::byte>(value); }
  void u16(std::size_t at, std::uint16_t value) {
    u8(at, static_cast<std::uint8_t>(value & 0xFFU));
    u8(at + 1, static_cast<std::uint8_t>(value >> 8U));
  }
  void u32(std::size_t at, std::uint32_t value) {
    u16(at, static_cast<std::uint16_t>(value & 0xFFFFU));
    u16(at + 2, static_cast<std::uint16_t>(value >> 16U));
  }
  void text(std::size_t at, std::string_view text) {
    for (std::size_t i = 0; i < text.size(); ++i) {
      u8(at + i, static_cast<std::uint8_t>(text[i]));
    }
  }

  [[nodiscard]] std::span<const std::byte> span() const { return bytes_; }
  [[nodiscard]] std::vector<std::byte> take() && { return std::move(bytes_); }

private:
  std::vector<std::byte> bytes_;
};

inline constexpr std::size_t TableHeader = 8;

// One creature (card 0), one option (card 1) and one evolve card (card 2), with made-up values. The
// creature's last byte, which no field keeps, is set.
inline Bytes cardTable() {
  Bytes table{TableHeader + CreatureRecordSize + OptionRecordSize + EvolveRecordSize};
  table.text(0, "0ACD");
  table.u16(4, 1);
  table.u8(6, 1);
  table.u8(7, 1);

  std::size_t at = TableHeader;
  table.text(at + 3, "Alpha");
  table.u8(at + 0x19, 12);
  table.u8(at + 0x1A, 0x21);
  table.u8(at + 0x1B, 30);
  table.u8(at + 0x1C, 10);
  table.u16(at + 0x1E, 900);
  table.u16(at + 0x20, 500);
  table.text(at + 0x26, "Strike");
  table.u16(at + 0x3C, 300);
  table.u16(at + 0x58, static_cast<std::uint16_t>(-10));
  // Condition 0 active: operand 0 = source 21, operand 3 = constant 2, compare 2.
  table.u8(at + 0x74, 1);
  table.u16(at + 0x74 + 2, 21);
  table.u16(at + 0x74 + 14 + 6, 2);
  table.u8(at + 0x74 + 26, 2);
  // Condition 1 inactive, with leftover bytes that must not show.
  table.u16(at + 0x94 + 2, 99);
  // Action 1 active (action 0 inactive): kind 10, operands (11,0) (0,100) (23,0), ops 0 and 2.
  table.u8(at + 0xC4, 1);
  table.u8(at + 0xC4 + 1, 10);
  table.u16(at + 0xC4 + 2, 11);
  table.u16(at + 0xC4 + 4, 0);
  table.u16(at + 0xC4 + 6, 23);
  table.u16(at + 0xC4 + 10, 100);
  table.u8(at + 0xC4 + 15, 2);
  table.u8(at + 0xE4, 5);
  table.u8(at + 0xE6, 1);
  table.text(at + 0xE7, "Line one");
  table.text(at + 0xE7 + 0x15, "Line *a0 two");
  table.u8(at + 0x13B, 4);

  at += CreatureRecordSize;
  table.text(at + 3, "Beta");
  table.u8(at + 0x19, 35);
  table.u8(at + 0x5C, 1);
  table.u8(at + 0x5C + 1, 52);
  table.u8(at + 0x8C, 2);
  table.text(at + 0x8D, "Counter.");

  at += OptionRecordSize;
  table.text(at + 3, "Gamma");
  table.u8(at + 0x19, 14);
  table.u8(at + 0x1A, 6);
  table.text(at + 0x1B, "Evolve *ea to *e4.");
  return table;
}

// Decks of the cards 0 to 2 in turn, the first with a name, an owner and its other fields set.
inline Bytes deckTable(std::size_t count) {
  Bytes bytes{TableHeader + (count * DeckRecordSize)};
  bytes.text(0, "30KD");
  bytes.u8(4, static_cast<std::uint8_t>(count));
  for (std::size_t deck = 0; deck < count; ++deck) {
    for (std::size_t slot = 0; slot < 30; ++slot) {
      bytes.u16(TableHeader + (deck * DeckRecordSize) + (slot * 2),
                static_cast<std::uint16_t>(slot % 3));
    }
  }
  bytes.text(TableHeader + 0x3C, "First");
  bytes.text(TableHeader + 0x4F, "Owner");
  bytes.u8(TableHeader + 0x64, 1);
  bytes.u8(TableHeader + 0x67, 3);
  bytes.u8(TableHeader + 0x69, 0x93);
  bytes.u8(TableHeader + 0x6A, 32);
  bytes.u8(TableHeader + 0x6B, 2);
  bytes.u8(TableHeader + 0x6D, 1);
  return bytes;
}

// A drive of files given by path ("CARD/LC000.TIM", "CARD2.CDD"): one level of folders, each
// folder a run of entries ending at a zero key, then every file on its own sectors.
class DriveImage {
public:
  void addFile(const std::string& path, std::vector<std::byte> bytes) {
    files_[path] = std::move(bytes);
  }

  [[nodiscard]] std::vector<std::byte> build() const {
    std::map<std::string, std::vector<std::string>> folders{{"", {}}};
    for (const auto& [path, bytes] : files_) {
      const auto slash = path.find('/');
      folders[slash == std::string::npos ? "" : path.substr(0, slash)].push_back(path);
    }
    // The root lists its folders, then its files.
    std::vector<std::string> rootEntries;
    for (const auto& [folder, paths] : folders) {
      if (!folder.empty()) {
        rootEntries.push_back(folder + "/");
      }
    }
    for (const auto& path : folders[""]) {
      rootEntries.push_back(path);
    }
    std::map<std::string, std::uint32_t> sectorOf;
    std::uint32_t next = sectorsFor(rootEntries.size());
    for (const auto& [folder, paths] : folders) {
      if (!folder.empty()) {
        sectorOf[folder + "/"] = next;
        next += sectorsFor(paths.size());
      }
    }
    for (const auto& [path, bytes] : files_) {
      sectorOf[path] = next;
      next += static_cast<std::uint32_t>((bytes.size() + drv::DriveSectorSize - 1) /
                                         drv::DriveSectorSize);
    }
    std::vector<std::byte> drive(std::size_t{next} * drv::DriveSectorSize);
    writeFolder(drive, 0, rootEntries, sectorOf);
    for (const auto& [folder, paths] : folders) {
      if (!folder.empty()) {
        writeFolder(drive, sectorOf.at(folder + "/"), paths, sectorOf);
      }
    }
    for (const auto& [path, bytes] : files_) {
      std::ranges::copy(bytes,
                        drive.begin() + static_cast<std::ptrdiff_t>(std::size_t{sectorOf.at(path)} *
                                                                    drv::DriveSectorSize));
    }
    return drive;
  }

private:
  static std::uint32_t sectorsFor(std::size_t entries) {
    return static_cast<std::uint32_t>(
        (((entries + 1) * drv::DriveEntrySize) + drv::DriveSectorSize - 1) / drv::DriveSectorSize);
  }

  static void put32(std::vector<std::byte>& drive, std::size_t at, std::uint32_t value) {
    for (std::size_t i = 0; i < 4; ++i) {
      drive[at + i] = static_cast<std::byte>((value >> (8 * i)) & 0xFFU);
    }
  }

  void writeFolder(std::vector<std::byte>& drive, std::uint32_t sector,
                   const std::vector<std::string>& entries,
                   const std::map<std::string, std::uint32_t>& sectorOf) const {
    for (std::size_t i = 0; i < entries.size(); ++i) {
      const std::string& path = entries[i];
      const std::size_t at =
          (std::size_t{sector} * drv::DriveSectorSize) + (i * drv::DriveEntrySize);
      std::string name = path;
      std::uint32_t key = drv::DriveFolderKey;
      std::uint32_t size = 0;
      if (path.ends_with('/')) {
        name.pop_back();
      } else {
        name = name.substr(name.rfind('/') == std::string::npos ? 0 : name.rfind('/') + 1);
        const auto dot = name.rfind('.');
        const std::string extension = name.substr(dot + 1);
        name.resize(dot);
        key = 0x01U | (static_cast<std::uint32_t>(extension[0]) << 8U) |
              (static_cast<std::uint32_t>(extension[1]) << 16U) |
              (static_cast<std::uint32_t>(extension[2]) << 24U);
        size = static_cast<std::uint32_t>(files_.at(path).size());
      }
      put32(drive, at, key);
      put32(drive, at + 4, sectorOf.at(path));
      put32(drive, at + 8, size);
      for (std::size_t c = 0; c < name.size() && c < 16; ++c) {
        drive[at + 16 + c] = static_cast<std::byte>(name[c]);
      }
    }
  }

  std::map<std::string, std::vector<std::byte>> files_;
};

} // namespace dwe::formats::duel::test
