#pragma once

#include <ByteReader.hpp>
#include <CoreYaml.hpp>
#include <EfeAnalysis.hpp>
#include <EffectEfeYaml.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

namespace dwe::formats::effect {

// The data area's values as YAML. The analysis keeps every item inside the payload, so the reads
// cannot miss.
class EfeDataBytes {
public:
  explicit EfeDataBytes(std::span<const std::byte> payload) : reader_(payload) {}

  [[nodiscard]] std::uint8_t byteAt(std::uint32_t at) const;
  [[nodiscard]] std::uint16_t halfAt(std::uint32_t at) const { return reader_.u16(at).value_or(0); }
  [[nodiscard]] std::int32_t wordAt(std::uint32_t at) const { return reader_.s32(at).value_or(0); }
  [[nodiscard]] bool isFill(std::uint32_t at, std::uint32_t size) const;
  // A signed value of 1, 2 or 4 bytes, or null when its bytes are fill: a variable that starts
  // without a value.
  [[nodiscard]] core::YamlNode valueAt(std::uint32_t at, std::uint32_t size) const;
  [[nodiscard]] core::YamlNode values(std::uint32_t at, std::size_t count,
                                      std::uint32_t size) const;
  [[nodiscard]] core::YamlNode rows(std::uint32_t at, std::size_t rowCount, std::size_t rowLength,
                                    std::uint32_t size) const;
  [[nodiscard]] core::YamlNode bytesText(std::uint32_t at, std::uint32_t size) const;

private:
  ByteReader reader_;
};

// Writes each item of the data area as YAML.
class EfeDataYaml {
public:
  EfeDataYaml(std::span<const std::byte> payload, const EfeYamlIds& ids)
      : bytes_(payload), ids_(&ids) {}

  [[nodiscard]] core::YamlNode dataItem(const EfeDataItem& item) const;

private:
  [[nodiscard]] core::YamlNode digimonOf(std::int16_t type) const;
  [[nodiscard]] core::YamlNode boneOffsets(const EfeDataItem& item) const;
  [[nodiscard]] core::YamlNode parallaxSprites(const EfeDataItem& item) const;
  [[nodiscard]] core::YamlNode keyframes(const EfeDataItem& item) const;
  [[nodiscard]] core::YamlNode clutRowColors(const EfeDataItem& item) const;
  [[nodiscard]] core::YamlNode tileMap(std::uint32_t at) const;
  void setClutRow(core::YamlNode& node, const EfeDataItem& item) const;
  void setArgumentValues(core::YamlNode& node, const EfeDataItem& item) const;
  void setInstances(core::YamlNode& node, const EfeDataItem& item) const;
  void setTable(core::YamlNode& node, const EfeDataItem& item) const;

  EfeDataBytes bytes_;
  const EfeYamlIds* ids_;
};

} // namespace dwe::formats::effect
