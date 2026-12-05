#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <EffectScript.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace dwe::assets::effect {

// Writes the items of script.yaml's data list into the script's data area, which must already
// span it, in the original's little-endian layouts; bone offsets are also kept by name.
class DataWriter {
public:
  explicit DataWriter(EffectScript& program) : program_(&program) {}

  core::Result<void> item(const core::YamlNode& node);

private:
  core::Result<void> itemOfKind(const core::YamlNode& node, std::string_view kind,
                                std::uint32_t at);
  core::Result<void> sizedItem(const core::YamlNode& node, std::string_view kind, std::uint32_t at);
  core::Result<void> int32Item(const core::YamlNode& node, std::uint32_t at);
  core::Result<void> write(const core::YamlNode& node, std::uint32_t at, std::int64_t value,
                           std::size_t size);
  core::Result<void> writeValue(const core::YamlNode& node, const core::YamlNode& value,
                                std::uint32_t at, std::size_t size);
  core::Result<void> writeList(const core::YamlNode& node, std::string_view key, std::uint32_t at,
                               std::size_t size);
  core::Result<void> writeBytes(const core::YamlNode& node, std::string_view key, std::uint32_t at);
  core::Result<void> clutColors(const core::YamlNode& node, std::uint32_t at);
  core::Result<void> boneOffsets(const core::YamlNode& node, std::uint32_t at);
  core::Result<EffectBoneOffset> boneOffset(const core::YamlNode& entry, std::uint32_t at);
  core::Result<void> tileMap(const core::YamlNode& node, std::uint32_t at);
  core::Result<void> parallaxSprites(const core::YamlNode& node, std::uint32_t at);
  core::Result<void> uvKeyframes(const core::YamlNode& node, std::uint32_t at);
  core::Result<void> instances(const core::YamlNode& node, std::uint32_t at);

  EffectScript* program_;
};

} // namespace dwe::assets::effect
