#include "UiPlainName.hpp"

#include <algorithm>

namespace dwe::ui {

bool isPlainName(std::string_view name) {
  return !name.empty() && name.size() <= MaxPlainNameLength &&
         std::ranges::all_of(name, [](char c) {
           return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
         });
}

std::string plainName(assets::YamlReader& reader, const core::YamlNode& node,
                      std::string_view problem) {
  std::string name = reader.text(node);
  if (reader.ok() && !isPlainName(name)) {
    reader.fail(node, problem);
  }
  return name;
}

} // namespace dwe::ui
