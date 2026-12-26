#include <ListedFileSystem.hpp>

#include <string_view>
#include <utility>

namespace dwe::assets {

namespace {

// The files of a folder, taken from the listing of the folder around it.
std::vector<std::string> filesInside(const std::vector<std::string>& around,
                                     const std::filesystem::path& folder) {
  const std::string prefix = pathText(folder.filename()) + '/';
  std::vector<std::string> files;
  for (const std::string_view file : around) {
    if (file.starts_with(prefix)) {
      files.emplace_back(file.substr(prefix.size()));
    }
  }
  return files;
}

} // namespace

core::Result<std::vector<std::string>>
ListedFileSystem::listFiles(const std::filesystem::path& folder) const {
  const std::scoped_lock lock{mutex_};
  if (const auto found = listings_.find(folder); found != listings_.end()) {
    return found->second;
  }
  if (const auto around = listings_.find(folder.parent_path()); around != listings_.end()) {
    if (auto files = filesInside(around->second, folder); !files.empty()) {
      return listings_.emplace(folder, std::move(files)).first->second;
    }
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
