#include "saves_backup.hpp"

#include <dwe/assets/file_system.hpp>
#include <dwe/content/zip_archive.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <system_error>
#include <vector>

namespace dwe::app {

namespace {

namespace fs = std::filesystem;

constexpr std::uint32_t LocalSignature = 0x04034B50;
constexpr std::uint32_t CentralSignature = 0x02014B50;
constexpr std::uint32_t EndSignature = 0x06054B50;
constexpr std::uint16_t VersionNeeded = 20;
// 1980-01-01 00:00: the archive does not depend on when it was made, so the same saves give the
// same bytes.
constexpr std::uint16_t DosDate = 0x0021;

std::uint32_t crc32(std::span<const std::byte> bytes) {
  static const std::array<std::uint32_t, 256> table = [] {
    std::array<std::uint32_t, 256> made{};
    for (std::uint32_t index = 0; index < 256; ++index) {
      std::uint32_t value = index;
      for (int bit = 0; bit < 8; ++bit) {
        value = (value & 1U) != 0 ? (value >> 1U) ^ 0xEDB88320U : value >> 1U;
      }
      made.at(index) = value;
    }
    return made;
  }();
  std::uint32_t crc = 0xFFFFFFFFU;
  for (const std::byte byte : bytes) {
    crc = table.at((crc ^ static_cast<std::uint32_t>(byte)) & 0xFFU) ^ (crc >> 8U);
  }
  return crc ^ 0xFFFFFFFFU;
}

void put16(std::vector<std::byte>& out, std::uint16_t value) {
  out.push_back(static_cast<std::byte>(value & 0xFFU));
  out.push_back(static_cast<std::byte>(value >> 8U));
}

void put32(std::vector<std::byte>& out, std::uint32_t value) {
  put16(out, static_cast<std::uint16_t>(value & 0xFFFFU));
  put16(out, static_cast<std::uint16_t>(value >> 16U));
}

void putText(std::vector<std::byte>& out, const std::string& text) {
  for (const char letter : text) {
    out.push_back(static_cast<std::byte>(letter));
  }
}

struct SavedFile {
  std::string name;
  std::vector<std::byte> bytes;
};

core::Result<std::vector<std::byte>> readWhole(const fs::path& file) {
  std::ifstream stream{file, std::ios::binary};
  if (!stream) {
    return core::fail(std::format("cannot read {}", assets::pathText(file)));
  }
  const std::vector<char> text{std::istreambuf_iterator<char>{stream}, {}};
  std::vector<std::byte> bytes;
  bytes.reserve(text.size());
  std::ranges::transform(text, std::back_inserter(bytes),
                         [](char letter) { return static_cast<std::byte>(letter); });
  return bytes;
}

core::Result<void> writeWhole(const fs::path& file, std::span<const std::byte> bytes) {
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  stream.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
  if (!stream.flush()) {
    return core::fail(std::format("cannot write {}", assets::pathText(file)));
  }
  return {};
}

std::vector<std::byte> buildArchive(const std::vector<SavedFile>& files) {
  std::vector<std::byte> out;
  std::vector<std::uint32_t> offsets;
  for (const SavedFile& file : files) {
    offsets.push_back(static_cast<std::uint32_t>(out.size()));
    put32(out, LocalSignature);
    put16(out, VersionNeeded);
    put16(out, 0); // flags
    put16(out, 0); // stored
    put16(out, 0); // time
    put16(out, DosDate);
    put32(out, crc32(file.bytes));
    put32(out, static_cast<std::uint32_t>(file.bytes.size()));
    put32(out, static_cast<std::uint32_t>(file.bytes.size()));
    put16(out, static_cast<std::uint16_t>(file.name.size()));
    put16(out, 0); // extra
    putText(out, file.name);
    out.insert(out.end(), file.bytes.begin(), file.bytes.end());
  }
  const auto directoryStart = static_cast<std::uint32_t>(out.size());
  for (std::size_t index = 0; index < files.size(); ++index) {
    const SavedFile& file = files[index];
    put32(out, CentralSignature);
    put16(out, VersionNeeded); // made by
    put16(out, VersionNeeded); // needed
    put16(out, 0);             // flags
    put16(out, 0);             // stored
    put16(out, 0);             // time
    put16(out, DosDate);
    put32(out, crc32(file.bytes));
    put32(out, static_cast<std::uint32_t>(file.bytes.size()));
    put32(out, static_cast<std::uint32_t>(file.bytes.size()));
    put16(out, static_cast<std::uint16_t>(file.name.size()));
    put16(out, 0); // extra
    put16(out, 0); // comment
    put16(out, 0); // disk
    put16(out, 0); // internal attributes
    put32(out, 0); // external attributes
    put32(out, offsets[index]);
    putText(out, file.name);
  }
  const auto directorySize = static_cast<std::uint32_t>(out.size()) - directoryStart;
  put32(out, EndSignature);
  put16(out, 0); // this disk
  put16(out, 0); // directory disk
  put16(out, static_cast<std::uint16_t>(files.size()));
  put16(out, static_cast<std::uint16_t>(files.size()));
  put32(out, directorySize);
  put32(out, directoryStart);
  put16(out, 0); // comment
  return out;
}

// The backup's files, read and checked.
core::Result<std::vector<SavedFile>> readBackup(const fs::path& archive) {
  const auto zip = content::ZipArchive::open(archive);
  if (!zip) {
    return std::unexpected{zip.error()};
  }
  if (zip->entries().empty()) {
    return core::fail("the backup holds no files");
  }
  if (zip->entries().size() > MaxBackupFiles) {
    return core::fail("the backup holds too many files to be a backup of saves");
  }
  std::vector<SavedFile> files;
  for (const content::ZipEntry& entry : zip->entries()) {
    auto bytes = zip->read(entry);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    files.push_back({.name = entry.name, .bytes = std::move(*bytes)});
  }
  return files;
}

} // namespace

core::Result<std::size_t> writeSavesBackup(const fs::path& saves, const fs::path& archive) {
  std::error_code error;
  if (!fs::is_directory(saves, error)) {
    return core::fail("nothing to back up: there is no saves folder");
  }
  std::vector<SavedFile> files;
  for (fs::recursive_directory_iterator it{saves, error}, end; !error && it != end;
       it.increment(error)) {
    if (!it->is_regular_file(error)) {
      continue;
    }
    auto bytes = readWhole(it->path());
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    files.push_back({.name = it->path().lexically_relative(saves).generic_string(),
                     .bytes = std::move(*bytes)});
  }
  if (error) {
    return core::fail(std::format("cannot read the saves: {}", error.message()));
  }
  if (files.empty()) {
    return core::fail("nothing to back up: there are no saves");
  }
  if (files.size() > MaxBackupFiles) {
    return core::fail("too many files in the saves folder");
  }
  // Sorted, so the archive does not depend on the order the system lists the folder in.
  std::ranges::sort(files, {}, &SavedFile::name);
  const auto bytes = buildArchive(files);
  if (auto written = writeWhole(archive, bytes); !written) {
    return std::unexpected{written.error()};
  }
  return files.size();
}

core::Result<SavesBackupInfo> inspectSavesBackup(const fs::path& archive) {
  const auto files = readBackup(archive);
  if (!files) {
    return std::unexpected{files.error()};
  }
  SavesBackupInfo info;
  info.files = files->size();
  for (const SavedFile& file : *files) {
    info.bytes += file.bytes.size();
  }
  return info;
}

core::Result<fs::path> restoreSavesBackup(const fs::path& archive, const fs::path& saves,
                                          std::string_view stamp) {
  const auto files = readBackup(archive);
  if (!files) {
    return std::unexpected{files.error()};
  }
  fs::path incoming = saves;
  incoming += ".import";
  fs::path retired = saves;
  retired += std::format(".bak-{}", stamp);
  std::error_code error;
  // A stopped import's scratch is the only thing removed; the retired copies are never touched.
  fs::remove_all(incoming, error);
  for (const SavedFile& file : *files) {
    const fs::path target = incoming / fs::path{file.name};
    fs::create_directories(target.parent_path(), error);
    if (error) {
      fs::remove_all(incoming, error);
      return core::fail(std::format("cannot write the saves: {}", error.message()));
    }
    if (auto written = writeWhole(target, file.bytes); !written) {
      fs::remove_all(incoming, error);
      return std::unexpected{written.error()};
    }
  }
  const bool hadSaves = fs::exists(saves, error);
  if (hadSaves) {
    if (fs::exists(retired, error)) {
      fs::remove_all(incoming, error);
      return core::fail("a copy with that name already exists, try again in a moment");
    }
    fs::rename(saves, retired, error);
    if (error) {
      fs::remove_all(incoming, error);
      return core::fail(std::format("cannot keep the current saves: {}", error.message()));
    }
  }
  fs::rename(incoming, saves, error);
  if (error) {
    const std::string message = error.message();
    if (hadSaves) {
      fs::rename(retired, saves, error);
    }
    fs::remove_all(incoming, error);
    return core::fail(std::format("cannot put the backup in place: {}", message));
  }
  return hadSaves ? retired : fs::path{};
}

} // namespace dwe::app
