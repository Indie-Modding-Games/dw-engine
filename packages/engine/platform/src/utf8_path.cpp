#include "utf8_path.hpp"

#include <string>

namespace dwe::platform {

std::filesystem::path pathFromUtf8(const char* text) {
  return std::filesystem::path{std::u8string{reinterpret_cast<const char8_t*>(text)}};
}

} // namespace dwe::platform
