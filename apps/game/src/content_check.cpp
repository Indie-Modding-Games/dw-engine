#include "content_check.hpp"

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/pak.hpp>
#include <dwe/content/disc_install.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <format>
#include <string_view>
#include <system_error>
#include <vector>

namespace dwe::app {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t ChunkBytes = 1U << 20U;

ContentCheck damaged(std::string detail) {
  ContentCheck found;
  found.verdict = ContentVerdict::Damaged;
  found.detail = std::move(detail);
  return found;
}

// Reads one entry to its last byte, so the archive checks its SHA-1. Gives the problem or nothing.
std::string readEntry(const assets::PakFileSystem& pak, const assets::PakEntry& entry,
                      std::vector<std::byte>& chunk, const ContentCheckProgress& progress) {
  auto reader = pak.openFile(fs::path{pak.archive() / entry.path});
  if (!reader) {
    return reader.error().message;
  }
  std::uint64_t total = 0;
  for (;;) {
    if (progress.cancel.load()) {
      return {};
    }
    const auto read = (*reader)->read(chunk);
    if (!read) {
      return read.error().message;
    }
    if (*read == 0) {
      break;
    }
    total += *read;
  }
  if (total != entry.size) {
    return std::format("size {} instead of {}", total, entry.size);
  }
  return {};
}

} // namespace

std::uintmax_t installedContentBytes(const fs::path& userData) {
  std::uintmax_t total = 0;
  for (const std::string_view folder :
       {content::InstalledContentFolderName, content::PartialContentFolderName,
        content::StagedImagesFolderName}) {
    std::error_code error;
    for (fs::recursive_directory_iterator it{userData / folder, error}, end;
         !error && it != end; it.increment(error)) {
      std::error_code sizeError;
      if (it->is_regular_file(sizeError)) {
        const auto size = it->file_size(sizeError);
        total += sizeError ? 0 : size;
      }
    }
  }
  return total;
}

ContentCheck checkInstalledContent(const fs::path& content, ContentCheckProgress& progress) {
  if (!content::hasBasePack(content)) {
    ContentCheck none;
    none.verdict = ContentVerdict::NotInstalled;
    return none;
  }
  std::vector<fs::path> archives;
  std::error_code error;
  for (fs::directory_iterator it{content, error}, end; !error && it != end; it.increment(error)) {
    if (it->is_regular_file(error) && it->path().extension() == assets::PakExtension) {
      archives.push_back(it->path());
    }
  }
  if (error) {
    return damaged(std::format("cannot read the folder: {}", error.message()));
  }
  std::ranges::sort(archives);

  // The packs open first, so the progress counts every entry from the start.
  std::vector<std::unique_ptr<assets::PakFileSystem>> packs;
  std::size_t total = 0;
  for (const fs::path& archive : archives) {
    auto pak = assets::PakFileSystem::open(archive);
    if (!pak) {
      return damaged(std::format("{}: {}", archive.filename().string(), pak.error().message));
    }
    total += (*pak)->entries().size();
    packs.push_back(std::move(*pak));
  }
  progress.total = total;
  progress.done = 0;

  ContentCheck result;
  result.packs = packs.size();
  std::vector<std::byte> chunk(ChunkBytes);
  for (const auto& pak : packs) {
    for (const assets::PakEntry& entry : pak->entries()) {
      if (progress.cancel.load()) {
        result.verdict = ContentVerdict::Cancelled;
        return result;
      }
      if (const std::string problem = readEntry(*pak, entry, chunk, progress); !problem.empty()) {
        ContentCheck found = damaged(std::format("{}: {}: {}", pak->archive().filename().string(),
                                                 entry.path, problem));
        found.packs = result.packs;
        found.entries = result.entries;
        return found;
      }
      ++result.entries;
      progress.done = result.entries;
    }
  }
  if (progress.cancel.load()) {
    result.verdict = ContentVerdict::Cancelled;
  }
  return result;
}

} // namespace dwe::app
