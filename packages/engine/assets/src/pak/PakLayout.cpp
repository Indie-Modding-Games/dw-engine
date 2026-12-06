#include "pak/PakLayout.hpp"

#include <AssetId.hpp>
#include <CoreBytes.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace dwe::assets::pak {

namespace {

constexpr std::uint32_t CompressionMask = 0xFF;

// The fields of one table of contents row, as stored.
struct RawEntry {
  std::uint64_t offset = 0;
  std::uint64_t storedSize = 0;
  std::uint64_t size = 0;
  std::uint32_t nameOffset = 0;
  std::uint32_t nameSize = 0;
  std::uint32_t flags = 0;
  std::uint64_t reserved = 0;
};

RawEntry rawEntryAt(std::span<const std::byte> entry) {
  return RawEntry{.offset = core::littleEndianAt<std::uint64_t>(entry, 0x00),
                  .storedSize = core::littleEndianAt<std::uint64_t>(entry, 0x08),
                  .size = core::littleEndianAt<std::uint64_t>(entry, 0x10),
                  .nameOffset = core::littleEndianAt<std::uint32_t>(entry, 0x18),
                  .nameSize = core::littleEndianAt<std::uint32_t>(entry, 0x1C),
                  .flags = core::littleEndianAt<std::uint32_t>(entry, 0x20),
                  .reserved = core::littleEndianAt<std::uint64_t>(entry, 0x38)};
}

// How entry i is stored, or why it cannot be read.
core::Result<PakCompression> compressionOf(const Header& header, const RawEntry& raw,
                                           std::size_t i) {
  const std::uint32_t compression = raw.flags & CompressionMask;
  const bool zstd =
      compression == static_cast<std::uint32_t>(PakCompression::Zstd) && header.version >= 2;
  if (compression != static_cast<std::uint32_t>(PakCompression::None) && !zstd) {
    return core::fail(std::format("entry {} uses compression {}, which version {} does not have", i,
                                  compression, header.version));
  }
  if ((raw.flags & ~CompressionMask) != 0 || raw.reserved != 0) {
    return core::fail(std::format("entry {} has unknown flags", i));
  }
  if (!zstd && raw.storedSize != raw.size) {
    return core::fail(std::format("entry {} is stored uncompressed but its sizes differ", i));
  }
  if (zstd && raw.size > PakMaxEntrySize) {
    return core::fail(
        std::format("entry {} expands to {} bytes, more than a .pak entry may", i, raw.size));
  }
  return zstd ? PakCompression::Zstd : PakCompression::None;
}

std::optional<std::string> placeProblem(const Header& header, const RawEntry& raw,
                                        std::size_t namesSize, std::size_t i) {
  if (raw.offset < PakHeaderSize || raw.offset % header.alignment != 0 ||
      raw.offset > header.tocOffset || raw.storedSize > header.tocOffset - raw.offset) {
    return std::format("entry {} lies outside the data", i);
  }
  if (std::uint64_t{raw.nameOffset} + raw.nameSize > namesSize) {
    return std::format("the name of entry {} lies outside the names", i);
  }
  return std::nullopt;
}

// The path of entry i, which must give an asset id after the previous entry's.
core::Result<std::string> pathOf(std::span<const std::byte> names, const RawEntry& raw,
                                 std::size_t i, std::optional<AssetId>& previous) {
  std::string path{textOf(names.subspan(raw.nameOffset, raw.nameSize))};
  auto id = assetIdOfFile(path);
  if (!id || path == ManifestName) {
    return core::fail(std::format("entry {} has the invalid name '{}'", i, path));
  }
  if (previous && !(*previous < *id)) {
    return core::fail(
        std::format("entry {} ('{}') is out of order or repeats an asset id", i, path));
  }
  previous = std::move(*id);
  return path;
}

} // namespace

std::uint64_t alignUp(std::uint64_t value, std::uint64_t alignment) {
  return (value + alignment - 1) / alignment * alignment;
}

std::string_view textOf(std::span<const std::byte> bytes) {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

Header parseHeader(std::span<const std::byte, PakHeaderSize> bytes) {
  return Header{.version = core::littleEndianAt<std::uint32_t>(bytes, 0x08),
                .flags = core::littleEndianAt<std::uint32_t>(bytes, 0x0C),
                .entryCount = core::littleEndianAt<std::uint32_t>(bytes, 0x10),
                .alignment = core::littleEndianAt<std::uint32_t>(bytes, 0x14),
                .tocOffset = core::littleEndianAt<std::uint64_t>(bytes, 0x18),
                .namesOffset = core::littleEndianAt<std::uint64_t>(bytes, 0x20),
                .namesSize = core::littleEndianAt<std::uint64_t>(bytes, 0x28),
                .manifestOffset = core::littleEndianAt<std::uint64_t>(bytes, 0x30),
                .manifestSize = core::littleEndianAt<std::uint64_t>(bytes, 0x38)};
}

std::optional<std::string> headerProblem(const Header& header, std::uint64_t fileSize) {
  if (header.version < PakOldestVersion || header.version > PakVersion) {
    return std::format("version {} is not supported (this build reads versions {} to {})",
                       header.version, PakOldestVersion, PakVersion);
  }
  if (header.flags != 0) {
    return std::format("unknown header flags {:#x}", header.flags);
  }
  if (header.alignment < PakAlignment || (header.alignment & (header.alignment - 1)) != 0) {
    return std::format("the alignment {} is not a power of two of at least {}", header.alignment,
                       PakAlignment);
  }
  if (header.tocOffset < PakHeaderSize || header.tocOffset % header.alignment != 0 ||
      header.tocOffset > fileSize) {
    return std::format("the table of contents at {} is out of place", header.tocOffset);
  }
  const std::uint64_t tocSize = std::uint64_t{header.entryCount} * PakEntrySize;
  if (tocSize > fileSize - header.tocOffset || header.namesOffset != header.tocOffset + tocSize) {
    return "the names do not follow the table of contents";
  }
  if (header.namesSize > fileSize - header.namesOffset ||
      header.manifestOffset != header.namesOffset + header.namesSize) {
    return "the manifest does not follow the names";
  }
  if (header.manifestSize != fileSize - header.manifestOffset) {
    return "the manifest does not end the file";
  }
  return std::nullopt;
}

core::Result<std::vector<PakEntry>> parseEntries(const Header& header,
                                                 std::span<const std::byte> index) {
  const auto names = index.subspan(header.namesOffset - header.tocOffset, header.namesSize);
  std::vector<PakEntry> entries;
  entries.reserve(header.entryCount);
  std::optional<AssetId> previous;
  for (std::size_t i = 0; i < header.entryCount; ++i) {
    const auto entry = index.subspan(i * PakEntrySize, PakEntrySize);
    const RawEntry raw = rawEntryAt(entry);
    const auto compression = compressionOf(header, raw, i);
    if (!compression) {
      return std::unexpected{compression.error()};
    }
    if (auto problem = placeProblem(header, raw, names.size(), i)) {
      return core::fail(std::move(*problem));
    }
    auto path = pathOf(names, raw, i, previous);
    if (!path) {
      return std::unexpected{path.error()};
    }
    PakEntry& added = entries.emplace_back(PakEntry{.path = std::move(*path),
                                                    .offset = raw.offset,
                                                    .size = raw.size,
                                                    .storedSize = raw.storedSize,
                                                    .compression = *compression,
                                                    .sha1 = {}});
    std::ranges::copy(entry.subspan(0x24, added.sha1.size()), added.sha1.begin());
  }
  return entries;
}

std::vector<std::byte> headerBytes(const Header& header) {
  std::vector<std::byte> bytes(PakHeaderSize);
  std::ranges::copy(Magic, bytes.begin());
  core::storeLittleEndian(bytes, 0x08, header.version);
  core::storeLittleEndian(bytes, 0x0C, header.flags);
  core::storeLittleEndian(bytes, 0x10, header.entryCount);
  core::storeLittleEndian(bytes, 0x14, header.alignment);
  core::storeLittleEndian(bytes, 0x18, header.tocOffset);
  core::storeLittleEndian(bytes, 0x20, header.namesOffset);
  core::storeLittleEndian(bytes, 0x28, header.namesSize);
  core::storeLittleEndian(bytes, 0x30, header.manifestOffset);
  core::storeLittleEndian(bytes, 0x38, header.manifestSize);
  return bytes;
}

std::vector<std::byte> indexBytes(std::span<const PakEntry> entries,
                                  std::span<const std::byte> manifest) {
  std::vector<std::byte> index(entries.size() * PakEntrySize);
  std::uint32_t nameOffset = 0;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const PakEntry& entry = entries[i];
    const auto bytes = std::span{index}.subspan(i * PakEntrySize, PakEntrySize);
    core::storeLittleEndian(bytes, 0x00, entry.offset);
    core::storeLittleEndian(bytes, 0x08, entry.storedSize);
    core::storeLittleEndian(bytes, 0x10, entry.size);
    core::storeLittleEndian(bytes, 0x18, nameOffset);
    core::storeLittleEndian(bytes, 0x1C, static_cast<std::uint32_t>(entry.path.size()));
    core::storeLittleEndian(bytes, 0x20, static_cast<std::uint32_t>(entry.compression));
    std::ranges::copy(entry.sha1, bytes.begin() + 0x24);
    nameOffset += static_cast<std::uint32_t>(entry.path.size());
  }
  for (const PakEntry& entry : entries) {
    const auto name = std::as_bytes(std::span{entry.path});
    index.insert(index.end(), name.begin(), name.end());
  }
  index.insert(index.end(), manifest.begin(), manifest.end());
  return index;
}

} // namespace dwe::assets::pak
