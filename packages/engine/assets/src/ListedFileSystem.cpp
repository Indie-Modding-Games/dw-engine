#include <dwe/assets/ListedFileSystem.hpp>

namespace dwe::assets {

core::Result<std::vector<std::string>>
ListedFileSystem::listFiles(const std::filesystem::path& folder) const {
  const std::scoped_lock lock{mutex_};
  if (const auto found = listings_.find(folder); found != listings_.end()) {
    return found->second;
  }
  auto listed = files_->listFiles(folder);
  if (listed) {
    listings_.emplace(folder, *listed);
  }
  return listed;
}

core::Result<std::vector<std::byte>>
ListedFileSystem::readFile(const std::filesystem::path& file) const {
  return files_->readFile(file);
}

core::Result<std::uint64_t> ListedFileSystem::fileSize(const std::filesystem::path& file) const {
  return files_->fileSize(file);
}

core::Result<std::unique_ptr<FileReader>>
ListedFileSystem::openFile(const std::filesystem::path& file) const {
  return files_->openFile(file);
}

} // namespace dwe::assets
