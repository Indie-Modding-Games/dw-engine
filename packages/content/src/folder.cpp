#include "folder.hpp"

#include <system_error>

namespace dwe::content {

bool isFolder(const std::filesystem::path& path) {
  std::error_code error;
  return std::filesystem::is_directory(path, error);
}

} // namespace dwe::content
