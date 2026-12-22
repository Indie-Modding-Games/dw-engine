#pragma once

#include <CoreError.hpp>
#include <DriveArchive.hpp>
#include <MemoryImage.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "extractor.hpp"

// A drive file of the card game's disc (B.DRV, P.DRV) with its file system read
// (apps/docs/formats/card-duel.md#drives-drv).
namespace dwe::dwx::duel_drive {

struct OpenDrive {
  std::string name;
  std::vector<std::byte> bytes;
  formats::drv::DriveArchive archive;

  // One file's bytes by its path ("EVENT/UNIT00.MSD"), or why it cannot be read.
  [[nodiscard]] core::Result<std::span<const std::byte>> file(std::string_view path) const;
  // One overlay file as the memory it is loaded into at loadAddress.
  [[nodiscard]] core::Result<formats::exe::MemoryImage> overlay(std::string_view path,
                                                                std::uint32_t loadAddress) const;
  // An extraction of this drive that starts with its file system's warnings as unknowns.
  [[nodiscard]] Extraction extraction() const;
  // Where a file is, for the coverage report: "B.DRV/CARD2.CDD".
  [[nodiscard]] std::string place(std::string_view path) const;
};

core::Result<OpenDrive> openDrive(const Disc& disc, const formats::disc::IsoFile& file);

// Lists the files an extractor does not take as unknowns, counted by folder.
void listUntaken(Extraction& extraction, const OpenDrive& drive, bool (*taken)(std::string_view));

} // namespace dwe::dwx::duel_drive
