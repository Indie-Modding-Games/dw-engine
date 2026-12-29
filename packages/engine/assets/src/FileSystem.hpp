#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {

// Why the last open of a file on this thread failed, as the system words it: on Windows its own
// reason, which tells a file another program holds (a sharing violation) from one the user may not
// read.
[[nodiscard]] std::string lastOpenError();

// A file read from its start in pieces, for files too big to hold whole (the frames of a movie).
class FileReader {
public:
  FileReader() = default;
  virtual ~FileReader() = default;
  FileReader(const FileReader&) = delete;
  FileReader& operator=(const FileReader&) = delete;
  FileReader(FileReader&&) = delete;
  FileReader& operator=(FileReader&&) = delete;

  // Fills into with the next bytes of the file and returns how many it wrote: fewer than asked
  // only at the end of the file, 0 after it.
  [[nodiscard]] virtual core::Result<std::size_t> read(std::span<std::byte> into) = 0;
};

// Where packs are read from: folders on disk, .pak archives (PakFileSystem) or files kept in memory
// for tests. The virtual file system only talks to this interface. Its const functions may be
// called from several threads at once.
class FileSystem {
public:
  FileSystem() = default;
  virtual ~FileSystem() = default;
  FileSystem(const FileSystem&) = delete;
  FileSystem& operator=(const FileSystem&) = delete;
  FileSystem(FileSystem&&) = delete;
  FileSystem& operator=(FileSystem&&) = delete;

  // Lists the files under a folder, at any depth, as paths relative to it with '/' between folders,
  // in no particular order. Files and folders whose name starts with '.' are left out.
  [[nodiscard]] virtual core::Result<std::vector<std::string>>
  listFiles(const std::filesystem::path& folder) const = 0;

  // Reads a whole file.
  [[nodiscard]] virtual core::Result<std::vector<std::byte>>
  readFile(const std::filesystem::path& file) const = 0;

  // The size of a file in bytes, as readFile would return it, without reading it.
  [[nodiscard]] virtual core::Result<std::uint64_t>
  fileSize(const std::filesystem::path& file) const = 0;

  // Opens a file to read it in pieces. By default it reads the whole file first; the file systems
  // that can do better read it as it is asked for.
  [[nodiscard]] virtual core::Result<std::unique_ptr<FileReader>>
  openFile(const std::filesystem::path& file) const;
};

// The files on disk. Symbolic links are errors: a pack must not reach outside its folder.
class DiskFileSystem final : public FileSystem {
public:
  [[nodiscard]] core::Result<std::vector<std::string>>
  listFiles(const std::filesystem::path& folder) const override;
  [[nodiscard]] core::Result<std::vector<std::byte>>
  readFile(const std::filesystem::path& file) const override;
  [[nodiscard]] core::Result<std::uint64_t>
  fileSize(const std::filesystem::path& file) const override;
  [[nodiscard]] core::Result<std::unique_ptr<FileReader>>
  openFile(const std::filesystem::path& file) const override;
};

// Files kept in memory, for tests and for content built at run time.
class MemoryFileSystem final : public FileSystem {
public:
  MemoryFileSystem() = default;
  // A copy shares the files' bytes: adding or removing a file on one side leaves the other as it
  // was.
  MemoryFileSystem(const MemoryFileSystem& other);
  MemoryFileSystem& operator=(const MemoryFileSystem&) = delete;
  MemoryFileSystem(MemoryFileSystem&&) = delete;
  MemoryFileSystem& operator=(MemoryFileSystem&&) = delete;
  ~MemoryFileSystem() override = default;

  // Adds a file, or replaces it if it exists. Folders exist as long as they hold a file.
  void addFile(const std::filesystem::path& file, std::span<const std::byte> bytes);
  void addFile(const std::filesystem::path& file, std::vector<std::byte> bytes);
  void addFile(const std::filesystem::path& file, std::string_view text);
  // Adds a file whose bytes stay on disk, at `source`, and are read each time they are asked for.
  void linkFile(const std::filesystem::path& file, std::filesystem::path source);
  // Removes a file, if it exists.
  void removeFile(const std::filesystem::path& file);

  [[nodiscard]] core::Result<std::vector<std::string>>
  listFiles(const std::filesystem::path& folder) const override;
  [[nodiscard]] core::Result<std::vector<std::byte>>
  readFile(const std::filesystem::path& file) const override;
  [[nodiscard]] core::Result<std::uint64_t>
  fileSize(const std::filesystem::path& file) const override;

private:
  struct Entry {
    std::shared_ptr<const std::vector<std::byte>> bytes;
    // Where the file is when it has no bytes here.
    std::filesystem::path source;
  };

  // Keyed by the normalized path with '/' separators.
  std::map<std::string, Entry, std::less<>> files_;
};

// Returns a path as UTF-8 with '/' separators, for messages and asset ids.
std::string pathText(const std::filesystem::path& path);

// Writes text to a file, replacing what it held; false when it could not be written whole.
bool writeWholeFile(const std::filesystem::path& file, std::string_view text);

} // namespace dwe::assets
