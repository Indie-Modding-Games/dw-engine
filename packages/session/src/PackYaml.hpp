#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <string_view>
#include <vector>

namespace dwe::session {

// A YAML document of the mounted packs, parsed.
inline core::Result<core::YamlNode> readPackYaml(const assets::VirtualFileSystem& files,
                                                 const assets::AssetId& id) {
  return files.read(id).and_then([](const std::vector<std::byte>& bytes) {
    return core::parseYaml(
        std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
  });
}

// The same, by the asset id's text.
inline core::Result<core::YamlNode> readPackYaml(const assets::VirtualFileSystem& files,
                                                 std::string_view id) {
  auto parsed = assets::AssetId::parse(id);
  if (!parsed) {
    return std::unexpected{parsed.error()};
  }
  return readPackYaml(files, *parsed);
}

} // namespace dwe::session
