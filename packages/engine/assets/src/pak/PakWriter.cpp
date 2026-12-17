#include <AssetsPak.hpp>
#include <PackManifest.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <format>
#include <fstream>
#include <limits>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "pak/PakCodec.hpp"
#include "pak/PakLayout.hpp"

namespace dwe::assets {

namespace {

// How many files writePak holds in memory at once, read and compressed in parallel and then written
// in order.
constexpr std::size_t WriteBatch = 64;
constexpr unsigned WriterMaxThreads = 16;
constexpr std::array<std::byte, PakAlignment> Zeros{};

// The pack writePak archives: its manifest's bytes and id, and its asset files.
struct PackSource {
  std::vector<std::byte> manifest;
  std::string id;
  std::vector<PackFile> files;
};

core::Result<PackSource> readPackSource(const FileSystem& fileSystem,
                                        const std::filesystem::path& packRoot) {
  const std::filesystem::path manifestPath = packRoot / pak::ManifestName;
  auto manifest = fileSystem.readFile(manifestPath);
  if (!manifest) {
    return std::unexpected{manifest.error()};
  }
  auto parsed = parsePackManifest(pak::textOf(*manifest));
  if (!parsed) {
    return core::fail(std::format("{}: {}", pathText(manifestPath), parsed.error().message));
  }
  auto files = listPackFiles(fileSystem, packRoot);
  if (!files) {
    return core::fail(std::format("pack '{}': {}", parsed->id, files.error().message));
  }
  if (files->size() > std::numeric_limits<std::uint32_t>::max()) {
    return core::fail(std::format("pack '{}' has more files than a .pak holds", parsed->id));
  }
  return PackSource{
      .manifest = std::move(*manifest), .id = std::move(parsed->id), .files = std::move(*files)};
}

// A file as it goes into the archive.
struct Stored {
  core::Result<std::vector<std::byte>> bytes;
  std::uint64_t size = 0;
  PakCompression compression = PakCompression::None;
  core::Sha1Digest sha1{};
};

// Reads a file and compresses it when that makes it smaller.
Stored storeFile(const FileSystem& fileSystem, const std::filesystem::path& file) {
  Stored stored{.bytes = fileSystem.readFile(file)};
  if (!stored.bytes) {
    return stored;
  }
  stored.size = stored.bytes->size();
  stored.sha1 = core::sha1(*stored.bytes);
  auto compressed = pak::compress(*stored.bytes);
  if (!compressed) {
    stored.bytes = core::fail(std::format("{}: {}", pathText(file), compressed.error().message));
  } else if (*compressed) {
    stored.bytes = std::move(**compressed);
    stored.compression = PakCompression::Zstd;
  }
  return stored;
}

// Reads and compresses a batch of files on several threads, each into its own slot.
std::vector<Stored> storeBatch(const FileSystem& fileSystem, const std::filesystem::path& packRoot,
                               std::span<const PackFile> files) {
  std::vector<Stored> batch(files.size());
  std::atomic<std::size_t> next{0};
  const auto worker = [&] {
    for (std::size_t index = next++; index < batch.size(); index = next++) {
      batch[index] = storeFile(fileSystem, packRoot / files[index].path);
    }
  };
  const std::size_t threadCount =
      std::min<std::size_t>(std::clamp(std::thread::hardware_concurrency(), 1U, WriterMaxThreads),
                            std::max<std::size_t>(files.size(), 1));
  {
    std::vector<std::jthread> helpers;
    for (std::size_t i = 1; i < threadCount; ++i) {
      helpers.emplace_back(worker);
    }
    worker();
  }
  return batch;
}

// The archive as it is written: a blank header, the files in order, then the index and the real
// header.
class ArchiveWriter {
public:
  explicit ArchiveWriter(std::ofstream stream) : stream_(std::move(stream)) {
    write(std::vector<std::byte>(PakHeaderSize));
  }

  [[nodiscard]] bool isOpen() const { return static_cast<bool>(stream_); }

  core::Result<void> append(const std::string& path, const Stored& stored) {
    if (!stored.bytes) {
      return std::unexpected{stored.bytes.error()};
    }
    const std::uint64_t offset = padToAlignment();
    write(*stored.bytes);
    position_ = offset + stored.bytes->size();
    entries_.push_back(PakEntry{.path = path,
                                .offset = offset,
                                .size = stored.size,
                                .storedSize = stored.bytes->size(),
                                .compression = stored.compression,
                                .sha1 = stored.sha1});
    return {};
  }

  core::Result<std::vector<PakEntry>> finish(const PackSource& pack,
                                             const std::filesystem::path& archive) {
    const std::uint64_t tocOffset = padToAlignment();
    std::uint64_t namesSize = 0;
    for (const PakEntry& entry : entries_) {
      namesSize += entry.path.size();
    }
    if (namesSize > std::numeric_limits<std::uint32_t>::max()) {
      return core::fail(std::format("the file names of pack '{}' do not fit in a .pak", pack.id));
    }
    write(pak::indexBytes(entries_, pack.manifest));
    const std::uint64_t namesOffset = tocOffset + (entries_.size() * PakEntrySize);
    stream_.seekp(0);
    write(pak::headerBytes(pak::Header{.version = PakVersion,
                                       .entryCount = static_cast<std::uint32_t>(entries_.size()),
                                       .alignment = PakAlignment,
                                       .tocOffset = tocOffset,
                                       .namesOffset = namesOffset,
                                       .namesSize = namesSize,
                                       .manifestOffset = namesOffset + namesSize,
                                       .manifestSize = pack.manifest.size()}));
    stream_.close();
    if (!stream_) {
      return core::fail(std::format("cannot write '{}'", pathText(archive)));
    }
    return std::move(entries_);
  }

private:
  void write(std::span<const std::byte> bytes) {
    stream_.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
  }

  // Writes zeros up to the next aligned position and returns it.
  std::uint64_t padToAlignment() {
    const std::uint64_t aligned = pak::alignUp(position_, PakAlignment);
    write(std::span{Zeros}.first(static_cast<std::size_t>(aligned - position_)));
    position_ = aligned;
    return aligned;
  }

  std::ofstream stream_;
  std::uint64_t position_ = PakHeaderSize;
  std::vector<PakEntry> entries_;
};

} // namespace

core::Result<std::vector<PakEntry>> writePak(const FileSystem& fileSystem,
                                             const std::filesystem::path& packRoot,
                                             const std::filesystem::path& archive,
                                             const PakProgress& progress) {
  const auto pack = readPackSource(fileSystem, packRoot);
  if (!pack) {
    return std::unexpected{pack.error()};
  }
  ArchiveWriter writer{std::ofstream{archive, std::ios::binary | std::ios::trunc}};
  if (!writer.isOpen()) {
    return core::fail(std::format("cannot create '{}'", pathText(archive)));
  }
  const std::vector<PackFile>& files = pack->files;
  for (std::size_t first = 0; first < files.size(); first += WriteBatch) {
    const std::size_t count = std::min(WriteBatch, files.size() - first);
    const std::vector<Stored> batch =
        storeBatch(fileSystem, packRoot, std::span{files}.subspan(first, count));
    for (std::size_t index = 0; index < count; ++index) {
      if (auto appended = writer.append(files[first + index].path, batch[index]); !appended) {
        return std::unexpected{appended.error()};
      }
    }
    if (progress) {
      progress(first + count, files.size());
    }
  }
  return writer.finish(*pack, archive);
}

} // namespace dwe::assets
