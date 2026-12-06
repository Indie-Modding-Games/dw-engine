#include "ScriptSourceYaml.hpp"

#include <cstdint>
#include <format>

namespace dwe::game::field {

std::string readScriptSource(assets::YamlReader& reader, const core::YamlNode& item) {
  const core::YamlNode& source = reader.field(item, "source");
  if (!reader.expectKeys(source, "the source", {"script", "section"}, {"offset"})) {
    return {};
  }
  std::string text = std::format("script {}, section {}",
                                 reader.integer<std::int32_t>(reader.field(source, "script")),
                                 reader.integer<std::int32_t>(reader.field(source, "section")));
  if (const auto offset = reader.optionalInteger<std::int32_t>(source, "offset")) {
    text += std::format(", offset 0x{:04x}", *offset);
  }
  return text;
}

} // namespace dwe::game::field
