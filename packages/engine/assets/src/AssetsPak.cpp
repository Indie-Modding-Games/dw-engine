#include <AssetsPak.hpp>
#include <CatalogCache.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <format>
#include <fstream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "pak/PakCodec.hpp"
#include "pak/PakEntryReader.hpp"
#include "pak/PakLayout.hpp"

namespace dwe::assets {

namespace {

using pak::ManifestName;

std::string normalized(const std::filesystem::path& path) {
  std::string text = pathText(path.lexically_normal());
  while (text.size() > 1 && text.ends_with('/')) {
    text.pop_back();
  }
  return text;
}

// Reads count bytes at offset of an open file.
core::Result<std::vector<std::byte>> readAt(std::ifstream& stream,
                                            const std::filesystem::path& archive,
                                            std::uint64_t offset, std::uint64_t count) {
  std::vector<std::byte> bytes(static_cast<std::size_t>(count));
  stream.seekg(static_cast<std::streamoff>(offset));
  stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!stream || stream.gcount() != static_cast<std::streamsize>(bytes.size())) {
    return core::fail(std::format("cannot read '{}': it ends early", pathText(archive)));
  }
  return bytes;
}

} // namespace

core::Result<std::unique_ptr<PakFileSystem>>
PakFileSystem::open(const std::filesystem::path& archive) {
  const auto failure = [&](std::string_view problem) {
    return core::fail(std::format("'{}' is not a valid .pak: {}", pathText(archive), problem));
  };
  std::error_code error;
  const std::uint64_t fileSize = std::filesystem::file_size(archive, error);
  if (error) {
    return core::fail(std::format("cannot open '{}': {}", pathText(archive), error.message()));
  }
  if (fileSize < PakHeaderSize) {
    return failure("it is shorter than its header");
  }
  std::ifstream stream{archive, std::ios::binary};
  if (!stream) {
    return core::fail(std::format("cannot open '{}'", pathText(archive)));
  }
  const auto headerRead = readAt(stream, archive, 0, PakHeaderSize);
  if (!headerRead) {
    return std::unexpected{headerRead.error()};
  }
  const std::span<const std::byte, PakHeaderSize> bytes{headerRead->data(), PakHeaderSize};
  if (!std::ranges::equal(bytes.first<pak::Magic.size()>(), pak::Magic)) {
    return failure("it does not start with the .pak magic");
  }
  const pak::Header header = pak::parseHeader(bytes);
  if (const auto problem = pak::headerProblem(header, fileSize)) {
    return failure(*problem);
  }
  const auto index = readAt(stream, archive, header.tocOffset, fileSize - header.tocOffset);
  if (!index) {
    return std::unexpected{index.error()};
  }
  auto entries = pak::parseEntries(header, *index);
  if (!entries) {
    return failure(entries.error().message);
  }
  const auto manifestStart =
      index->begin() + static_cast<std::ptrdiff_t>(header.manifestOffset - header.tocOffset);
  std::vector<std::byte> manifest{manifestStart, index->end()};
  return std::make_unique<PakFileSystem>(OpenKey{}, archive, std::move(manifest),
                                         std::move(*entries));
}

core::Result<std::vector<std::string>>
PakFileSystem::listFiles(const std::filesystem::path& folder) const {
  if (normalized(folder) != normalized(archive_)) {
    return core::fail(std::format("cannot open folder '{}': the archive '{}' only has its own root",
                                  pathText(folder), pathText(archive_)));
  }
  std::vector<std::string> files;
  files.reserve(entries_.size() + 1);
  files.emplace_back(ManifestName);
  for (const PakEntry& entry : entries_) {
    files.push_back(entry.path);
  }
  return files;
}

core::Result<const PakEntry*> PakFileSystem::entryOf(const std::filesystem::path& file) const {
  const std::string archive = normalized(archive_);
  const std::string path = normalized(file);
  if (!path.starts_with(archive) || path.size() <= archive.size() + 1 ||
      path[archive.size()] != '/') {
    return core::fail(
        std::format("cannot read '{}': it is not in the archive '{}'", pathText(file), archive));
  }
  const std::string_view name = std::string_view{path}.substr(archive.size() + 1);
  if (name == ManifestName) {
    return nullptr;
  }
  // Sorted by asset id is also sorted by path: '.' sorts before every character an id may have.
  const auto entry = std::ranges::lower_bound(entries_, name, {}, &PakEntry::path);
  if (entry == entries_.end() || entry->path != name) {
    return core::fail(std::format("cannot read '{}': it does not exist", path));
  }
  return &*entry;
}

core::Result<std::uint64_t> PakFileSystem::fileSize(const std::filesystem::path& file) const {
  auto entry = entryOf(file);
  if (!entry) {
    return std::unexpected{entry.error()};
  }
  return *entry == nullptr ? manifest_.size() : (*entry)->size;
}

core::Result<std::vector<std::byte>>
PakFileSystem::readFile(const std::filesystem::path& file) const {
  auto found = entryOf(file);
  if (!found) {
    return std::unexpected{found.error()};
  }
  if (*found == nullptr) {
    return manifest_;
  }
  const PakEntry* entry = *found;
  const std::string path = normalized(file);
  std::ifstream stream{archive_, std::ios::binary};
  auto bytes = readAt(stream, archive_, entry->offset, entry->storedSize);
  if (!bytes) {
    return bytes;
  }
  if (entry->compression == PakCompression::Zstd) {
    bytes = pak::decompress(*bytes, entry->size);
    if (!bytes) {
      return core::fail(
          std::format("cannot read '{}': {}; the archive is damaged", path, bytes.error().message));
    }
  }
  if (core::sha1(*bytes) != entry->sha1) {
    return core::fail(std::format(
        "cannot read '{}': its bytes do not match their SHA-1; the archive is damaged", path));
  }
  return bytes;
}

core::Result<OpenedPacks> openPacks(const FileSystem& folders, std::span<const FoundPack> packs,
                                    PackOrigin origin, SpeciesTables species) {
  OpenedPacks opened;
  for (const FoundPack& pack : packs) {
    if (pack.kind == FoundPack::Kind::Folder) {
      opened.locations.push_back(PackLocation{
          .fileSystem = &folders, .root = pack.path, .fillsGaps = false, .origin = origin});
      continue;
    }
    auto archive = PakFileSystem::open(pack.path);
    if (!archive) {
      return std::unexpected{archive.error()};
    }
    opened.locations.push_back(PackLocation{
        .fileSystem = archive->get(), .root = pack.path, .fillsGaps = false, .origin = origin});
    opened.archives.push_back(std::move(*archive));
  }
  if (origin == PackOrigin::Engine && species == SpeciesTables::Derive) {
    if (auto added = addCatalogPack(opened); !added) {
      return std::unexpected{added.error()};
    }
  }
  return opened;
}

core::Result<std::unique_ptr<FileReader>>
PakFileSystem::openFile(const std::filesystem::path& file) const {
  auto found = entryOf(file);
  if (!found) {
    return std::unexpected{found.error()};
  }
  if (*found == nullptr) {
    return FileSystem::openFile(file);
  }
  std::ifstream stream{archive_, std::ios::binary};
  if (!stream) {
    return core::fail(std::format("cannot open '{}'", pathText(archive_)));
  }
  return pak::openEntryReader(normalized(file), std::move(stream), **found);
}

} // namespace dwe::assets
