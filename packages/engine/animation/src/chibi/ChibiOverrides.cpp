#include <AnimationChibi.hpp>
#include <CoreYaml.hpp>

#include <charconv>
#include <format>
#include <string>
#include <system_error>
#include <utility>

#include "chibi/ChibiYaml.hpp"

namespace dwe::animation {

namespace {

constexpr float MinFactor = 0.25F;
constexpr float MaxFactor = 4.0F;

core::Result<float> readFactor(const core::YamlNode& node) {
  if (const auto value = chibi::scalarNumber(node);
      value && *value >= MinFactor && *value <= MaxFactor) {
    return *value;
  }
  return core::failAt(node,
                      std::format("a factor must be a number from {} to {}", MinFactor, MaxFactor));
}

core::Result<std::uint32_t> readBone(const core::YamlNode& node, std::string_view text) {
  std::uint32_t value = 0;
  const char* last = text.data() + text.size();
  const auto parsed = std::from_chars(text.data(), last, value);
  if (parsed.ec == std::errc{} && parsed.ptr == last && !text.empty() && value < 256) {
    return value;
  }
  return core::failAt(node, "a bone must be a whole number from 0 to 255");
}

core::Result<void> readOff(ChibiOverride& override, const core::YamlNode& value) {
  if (!value.isScalar() || (value.text() != "true" && value.text() != "false")) {
    return core::failAt(value, "'off' must be true or false");
  }
  override.off = value.text() == "true";
  return {};
}

core::Result<void> readShape(ChibiOverride& override, const core::YamlNode& value) {
  override.shape = value.isScalar() ? bodyShapeNamed(value.text()) : std::nullopt;
  if (!override.shape) {
    return core::failAt(value, "'shape' must be biped, quadruped, winged, serpent or unknown");
  }
  return {};
}

core::Result<void> readHead(ChibiOverride& override, const core::YamlNode& value) {
  auto bone = readBone(value, value.isScalar() ? value.text() : "");
  if (!bone) {
    return std::unexpected{bone.error()};
  }
  override.head = *bone;
  return {};
}

core::Result<void> readParts(ChibiOverride& override, const core::YamlNode& value) {
  if (!value.isMapping()) {
    return core::failAt(value, "'parts' must map bones to parts");
  }
  for (const core::YamlEntry& part : value.entries()) {
    auto bone = readBone(part.value, part.key);
    if (!bone) {
      return std::unexpected{bone.error()};
    }
    const auto named = part.value.isScalar() ? bodyPartNamed(part.value.text()) : std::nullopt;
    if (!named) {
      return core::failAt(part.value, "a part must be head, neck, arm, leg, tail, wing or other");
    }
    override.parts[*bone] = *named;
  }
  return {};
}

core::Result<void> readScale(ChibiOverride& override, const core::YamlNode& value) {
  if (!value.isMapping()) {
    return core::failAt(value, "'scale' must map parts to factors");
  }
  ChibiProportions known;
  for (const core::YamlEntry& factor : value.entries()) {
    if (chibi::proportionNamed(known, factor.key) == nullptr) {
      return core::failAt(factor.value, std::format("unknown proportion '{}'", factor.key));
    }
    auto number = readFactor(factor.value);
    if (!number) {
      return std::unexpected{number.error()};
    }
    override.scale[factor.key] = *number;
  }
  return {};
}

core::Result<void> readEntry(ChibiOverride& override, const core::YamlEntry& entry) {
  if (entry.key == "off") {
    return readOff(override, entry.value);
  }
  if (entry.key == "shape") {
    return readShape(override, entry.value);
  }
  if (entry.key == "head") {
    return readHead(override, entry.value);
  }
  if (entry.key == "parts") {
    return readParts(override, entry.value);
  }
  if (entry.key == "scale") {
    return readScale(override, entry.value);
  }
  return core::failAt(entry.value, std::format("unknown key '{}'", entry.key));
}

core::Result<ChibiOverride> readOverride(const core::YamlNode& node) {
  if (!node.isMapping()) {
    return core::failAt(node, "a species' override must be a mapping");
  }
  ChibiOverride override;
  for (const core::YamlEntry& entry : node.entries()) {
    if (auto read = readEntry(override, entry); !read) {
      return std::unexpected{read.error()};
    }
  }
  return override;
}

} // namespace

core::Result<ChibiOverrides> parseChibiOverrides(std::string_view yaml) {
  auto root = core::parseYaml(yaml);
  if (!root) {
    return std::unexpected{root.error()};
  }
  ChibiOverrides overrides;
  if (!root->isMapping()) {
    return core::failAt(*root, "the chibi overrides must be a mapping with 'species'");
  }
  for (const core::YamlEntry& entry : root->entries()) {
    if (entry.key != "species") {
      return core::failAt(entry.value, std::format("unknown key '{}'", entry.key));
    }
    if (!entry.value.isMapping()) {
      return core::failAt(entry.value, "'species' must map model folders to overrides");
    }
    for (const core::YamlEntry& species : entry.value.entries()) {
      auto override = readOverride(species.value);
      if (!override) {
        return std::unexpected{override.error()};
      }
      overrides[species.key] = std::move(*override);
    }
  }
  return overrides;
}

} // namespace dwe::animation
