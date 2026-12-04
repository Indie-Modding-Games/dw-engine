#pragma once

#include <dwe/assets/file_system.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace dwe::assets {

// Another file system whose folder listings are read once and kept: mounting the same packs again
// (the engine's stack alone, then with the mods) walks their folders once. For folders that do not
// change while it lives.
class ListedFileSystem final : public FileSystem {
public:
  explicit ListedFileSystem(const FileSystem& files) : files_(&files) {}

  [[nodiscard]] core::Result<std::vector<std::string>>
  listFiles(const std::filesystem::path& folder) const override;
  [[nodiscard]] core::Result<std::vector<std::byte>>
  readFile(const std::filesystem::path& file) const override;
  [[nodiscard]] core::Result<std::uint64_t>
  fileSize(const std::filesystem::path& file) const override;
  [[nodiscard]] core::Result<std::unique_ptr<FileReader>>
  openFile(const std::filesystem::path& file) const override;

private:
  const FileSystem* files_;
  mutable std::mutex mutex_;
  mutable std::map<std::filesystem::path, std::vector<std::string>> listings_;
};

} // namespace dwe::assets
