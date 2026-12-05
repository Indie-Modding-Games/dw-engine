#include "text/TextKeys.hpp"

#include <algorithm>
#include <cstddef>
#include <format>

namespace dwe::assets::text {

bool isKeySegment(std::string_view segment) {
  return !segment.empty() && std::ranges::all_of(segment, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
}

bool isEntryKey(std::string_view key) {
  std::size_t start = 0;
  while (true) {
    const std::size_t dot = key.find(TextKeySeparator, start);
    if (!isKeySegment(key.substr(start, dot == std::string_view::npos ? std::string_view::npos
                                                                      : dot - start))) {
      return false;
    }
    if (dot == std::string_view::npos) {
      return true;
    }
    start = dot + 1;
  }
}

std::string tableIdText(const TextTableName& name) {
  const std::string_view folder =
      name.kind == TextTableKind::Engine ? EngineTextFolder : GameTextFolder;
  return std::format("{}/{}/{}", folder, name.language, name.name);
}

} // namespace dwe::assets::text
