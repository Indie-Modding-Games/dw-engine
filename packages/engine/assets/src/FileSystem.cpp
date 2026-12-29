#include <CoreMessage.hpp>
#include <FileSystem.hpp>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <fstream>
#include <memory>
#include <system_error>
#include <utility>

#include "messages.hpp"

namespace dwe::assets {

namespace {

bool isHidden(const std::filesystem::path& name) {
  return pathText(name).starts_with('.');
}

std::string keyOf(const std::filesystem::path& path) {
  std::string key = pathText(path.lexically_normal());
  while (key.size() > 1 && key.ends_with('/')) {
    key.pop_back();
  }
  return key;
}

// Opens a file to read it; a failure says the system's reason.
core::Result<std::ifstream> openToRead(const std::filesystem::path& file) {
  std::ifstream stream{file, std::ios::binary};
  if (!stream) {
    return core::fail(std::format("cannot open '{}': {}", pathText(file), lastOpenError()));
  }
  return stream;
}

// A file held whole in memory, read in pieces.
class BufferReader final : public FileReader {
public:
  explicit BufferReader(std::vector<std::byte> bytes) : bytes_(std::move(bytes)) {}

  core::Result<std::size_t> read(std::span<std::byte> into) override {
    const std::size_t count = std::min(into.size(), bytes_.size() - next_);
    std::copy_n(bytes_.begin() + static_cast<std::ptrdiff_t>(next_), count, into.begin());
    next_ += count;
    return count;
  }

private:
  std::vector<std::byte> bytes_;
  std::size_t next_ = 0;
};

// A file on disk, read as it is asked for.
class DiskFileReader final : public FileReader {
public:
  DiskFileReader(std::filesystem::path file, std::ifstream stream)
      : file_(std::move(file)), stream_(std::move(stream)) {}

  core::Result<std::size_t> read(std::span<std::byte> into) override {
    stream_.read(reinterpret_cast<char*>(into.data()), static_cast<std::streamsize>(into.size()));
    if (stream_.bad()) {
      return core::fail(std::format("cannot read '{}'", pathText(file_)));
    }
    return static_cast<std::size_t>(stream_.gcount());
  }

private:
  std::filesystem::path file_;
  std::ifstream stream_;
};

} // namespace

core::Result<std::unique_ptr<FileReader>>
FileSystem::openFile(const std::filesystem::path& file) const {
  auto bytes = readFile(file);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return std::make_unique<BufferReader>(std::move(*bytes));
}

core::Result<std::unique_ptr<FileReader>>
DiskFileSystem::openFile(const std::filesystem::path& file) const {
  std::error_code error;
  if (std::filesystem::is_symlink(file, error)) {
    return core::fail(std::format("'{}' is a symbolic link", pathText(file)));
  }
  auto stream = openToRead(file);
  if (!stream) {
    return std::unexpected{stream.error()};
  }
  return std::make_unique<DiskFileReader>(file, std::move(*stream));
}

std::string lastOpenError() {
#ifdef _WIN32
  // errno says "permission denied" both for a file another program holds and for one the user may
  // not read; the runtime keeps the system's own code too.
  if (const unsigned long code = _doserrno; code != 0) {
    return std::system_category().message(static_cast<int>(code));
  }
#endif
  return std::generic_category().message(errno);
}

std::string pathText(const std::filesystem::path& path) {
  const std::u8string text = path.generic_u8string();
  return std::string{reinterpret_cast<const char*>(text.data()), text.size()};
}

bool writeWholeFile(const std::filesystem::path& file, std::string_view text) {
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  stream.write(text.data(), static_cast<std::streamsize>(text.size()));
  stream.close();
  return static_cast<bool>(stream);
}

core::Result<std::vector<std::string>>
DiskFileSystem::listFiles(const std::filesystem::path& folder) const {
  std::error_code error;
  std::filesystem::recursive_directory_iterator entries{folder, error};
  if (error) {
    return core::fail(
        std::format("cannot open folder '{}': {}", pathText(folder), error.message()));
  }
  std::vector<std::string> files;
  for (; entries != std::filesystem::recursive_directory_iterator{}; entries.increment(error)) {
    if (error) {
      return core::fail(
          std::format("cannot list folder '{}': {}", pathText(folder), error.message()));
    }
    const std::filesystem::directory_entry& entry = *entries;
    if (isHidden(entry.path().filename())) {
      entries.disable_recursion_pending();
      continue;
    }
    if (entry.is_symlink(error)) {
      return core::fail(std::format("'{}' is a symbolic link", pathText(entry.path())));
    }
    if (entry.is_directory(error)) {
      continue;
    }
    if (!entry.is_regular_file(error)) {
      return core::fail(std::format("'{}' is not a regular file", pathText(entry.path())));
    }
    files.push_back(pathText(entry.path().lexically_relative(folder)));
  }
  if (error) {
    return core::fail(
        std::format("cannot list folder '{}': {}", pathText(folder), error.message()));
  }
  return files;
}

core::Result<std::uint64_t> DiskFileSystem::fileSize(const std::filesystem::path& file) const {
  std::error_code error;
  const std::uintmax_t size = std::filesystem::file_size(file, error);
  if (error) {
    return core::fail(
        core::formatMessage(messages::CannotReadFile, pathText(file), error.message()));
  }
  return size;
}

core::Result<std::vector<std::byte>>
DiskFileSystem::readFile(const std::filesystem::path& file) const {
  std::error_code error;
  const std::uintmax_t size = std::filesystem::file_size(file, error);
  if (error) {
    return core::fail(std::format("cannot read '{}': {}", pathText(file), error.message()));
  }
  auto stream = openToRead(file);
  if (!stream) {
    return std::unexpected{stream.error()};
  }
  std::vector<std::byte> bytes(static_cast<std::size_t>(size));
  stream->read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (stream->gcount() != static_cast<std::streamsize>(bytes.size())) {
    return core::fail(std::format("cannot read '{}': it changed while reading", pathText(file)));
  }
  return bytes;
}

MemoryFileSystem::MemoryFileSystem(const MemoryFileSystem& other) : files_{other.files_} {}

void MemoryFileSystem::addFile(const std::filesystem::path& file,
                               std::span<const std::byte> bytes) {
  addFile(file, std::vector<std::byte>{bytes.begin(), bytes.end()});
}

void MemoryFileSystem::addFile(const std::filesystem::path& file, std::vector<std::byte> bytes) {
  files_.insert_or_assign(
      keyOf(file), Entry{.bytes = std::make_shared<const std::vector<std::byte>>(std::move(bytes)),
                         .source = {}});
}

void MemoryFileSystem::addFile(const std::filesystem::path& file, std::string_view text) {
  addFile(file, std::as_bytes(std::span{text}));
}

void MemoryFileSystem::linkFile(const std::filesystem::path& file, std::filesystem::path source) {
  files_.insert_or_assign(keyOf(file), Entry{.bytes = nullptr, .source = std::move(source)});
}

void MemoryFileSystem::removeFile(const std::filesystem::path& file) {
  files_.erase(keyOf(file));
}

core::Result<std::vector<std::string>>
MemoryFileSystem::listFiles(const std::filesystem::path& folder) const {
  const std::string prefix = keyOf(folder) + '/';
  std::vector<std::string> files;
  bool exists = false;
  for (auto file = files_.lower_bound(prefix);
       file != files_.end() && file->first.starts_with(prefix); ++file) {
    exists = true;
    const std::string_view relative = std::string_view{file->first}.substr(prefix.size());
    const bool hidden = relative.starts_with('.') || relative.contains("/.");
    if (!hidden) {
      files.emplace_back(relative);
    }
  }
  if (!exists) {
    return core::fail(std::format("cannot open folder '{}': it does not exist", pathText(folder)));
  }
  return files;
}

core::Result<std::vector<std::byte>>
MemoryFileSystem::readFile(const std::filesystem::path& file) const {
  const auto found = files_.find(keyOf(file));
  if (found == files_.end()) {
    return core::fail(std::format("cannot read '{}': it does not exist", pathText(file)));
  }
  const Entry& entry = found->second;
  return entry.bytes ? *entry.bytes : DiskFileSystem{}.readFile(entry.source);
}

core::Result<std::uint64_t> MemoryFileSystem::fileSize(const std::filesystem::path& file) const {
  const auto found = files_.find(keyOf(file));
  if (found == files_.end()) {
    return core::fail(core::formatMessage(messages::FileMissing, pathText(file)));
  }
  const Entry& entry = found->second;
  return entry.bytes ? entry.bytes->size() : DiskFileSystem{}.fileSize(entry.source);
}

} // namespace dwe::assets
