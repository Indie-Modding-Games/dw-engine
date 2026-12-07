#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::test_support {

// A binary glTF (.glb), little-endian as the machines that run the tests, whose only content is one
// image, these PNG bytes, in its binary chunk.
inline std::vector<std::byte> glbWithPng(std::span<const std::byte> png) {
  std::string json =
      std::format(R"({{"asset":{{"version":"2.0"}},"buffers":[{{"byteLength":{0}}}],)"
                  R"("bufferViews":[{{"buffer":0,"byteLength":{0}}}],)"
                  R"("images":[{{"bufferView":0,"mimeType":"image/png"}}]}})",
                  png.size());
  json.append((4 - (json.size() % 4)) % 4, ' ');
  const std::size_t binSize = (png.size() + 3) / 4 * 4;
  std::vector<std::byte> glb;
  const auto u32 = [&glb](std::size_t value) {
    const auto word = static_cast<std::uint32_t>(value);
    std::array<std::byte, sizeof word> bytes{};
    std::memcpy(bytes.data(), &word, bytes.size());
    glb.insert(glb.end(), bytes.begin(), bytes.end());
  };
  const auto text = [&glb](std::string_view chars) {
    const auto bytes = std::as_bytes(std::span{chars});
    glb.insert(glb.end(), bytes.begin(), bytes.end());
  };
  text("glTF");
  u32(2);
  u32(12 + 8 + json.size() + 8 + binSize);
  u32(json.size());
  text("JSON");
  text(json);
  u32(binSize);
  text(std::string_view{"BIN\0", 4});
  glb.insert(glb.end(), png.begin(), png.end());
  glb.resize(glb.size() + (binSize - png.size()), std::byte{0});
  return glb;
}

} // namespace dwe::test_support
