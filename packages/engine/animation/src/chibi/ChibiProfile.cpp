#include <AnimationChibi.hpp>
#include <CoreYaml.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "chibi/ChibiYaml.hpp"

namespace dwe::animation {

namespace {

float quantile(const std::vector<float>& sorted, float share) {
  const float at = share * static_cast<float>(sorted.size() - 1);
  const auto below = static_cast<std::size_t>(std::floor(at));
  const std::size_t above = std::min(below + 1, sorted.size() - 1);
  const float t = at - static_cast<float>(below);
  return (sorted[below] * (1.0F - t)) + (sorted[above] * t);
}

core::Result<float> readNumber(const core::YamlNode& node) {
  if (const auto value = chibi::scalarNumber(node); value && *value >= 0.0F) {
    return *value;
  }
  return core::failAt(node, "a profile value must be a number of zero or more");
}

// The low, median and high of a ratio, and how many models gave them.
core::Result<ChibiRange> readRange(const core::YamlEntry& field) {
  ChibiRange range;
  for (const auto& [name, value] : std::array<std::pair<std::string_view, float*>, 3>{
           {{"low", &range.low}, {"median", &range.median}, {"high", &range.high}}}) {
    const core::YamlNode* node = field.value.find(name);
    if (node == nullptr) {
      return core::failAt(field.value, std::format("'{}' needs '{}'", field.key, name));
    }
    auto number = readNumber(*node);
    if (!number) {
      return std::unexpected{number.error()};
    }
    *value = *number;
  }
  if (const core::YamlNode* samples = field.value.find("samples")) {
    auto number = readNumber(*samples);
    if (!number) {
      return std::unexpected{number.error()};
    }
    range.samples = static_cast<std::uint32_t>(*number);
  }
  if (range.low <= 0.0F || range.low > range.median || range.median > range.high) {
    return core::failAt(field.value,
                        std::format("'{}' must have 0 < low <= median <= high", field.key));
  }
  return range;
}

core::Result<void> readShapeField(ChibiProfile::Shape& read, const core::YamlEntry& field) {
  if (field.key == "models") {
    auto models = readNumber(field.value);
    if (!models) {
      return std::unexpected{models.error()};
    }
    read.models = static_cast<std::uint32_t>(*models);
    return {};
  }
  const auto ratio = bodyRatioNamed(field.key);
  if (!ratio || !field.value.isMapping()) {
    return core::failAt(field.value, std::format("unknown ratio '{}'", field.key));
  }
  auto range = readRange(field);
  if (!range) {
    return std::unexpected{range.error()};
  }
  read.ranges[static_cast<std::size_t>(*ratio)] = *range;
  return {};
}

} // namespace

ChibiProfile profileOf(std::span<const std::pair<BodyShape, BodyMeasure>> models) {
  std::map<BodyShape, std::array<std::vector<float>, BodyRatioCount>> values;
  ChibiProfile profile;
  for (const auto& [shape, measured] : models) {
    if (shape == BodyShape::Unknown) {
      continue;
    }
    ++profile.shapes[shape].models;
    for (std::size_t r = 0; r < BodyRatioCount; ++r) {
      if (measured.ratios[r]) {
        values[shape][r].push_back(*measured.ratios[r]);
      }
    }
  }
  for (auto& [shape, ratios] : values) {
    for (std::size_t r = 0; r < BodyRatioCount; ++r) {
      std::vector<float>& sorted = ratios[r];
      if (sorted.size() < FewestProfileSamples) {
        continue;
      }
      std::ranges::sort(sorted);
      profile.shapes[shape].ranges[r] =
          ChibiRange{.low = sorted.front(),
                     .median = quantile(sorted, 0.5F),
                     .high = sorted.back(),
                     .samples = static_cast<std::uint32_t>(sorted.size())};
    }
  }
  return profile;
}

core::Result<ChibiProfile> parseChibiProfile(std::string_view yaml) {
  auto root = core::parseYaml(yaml);
  if (!root) {
    return std::unexpected{root.error()};
  }
  const core::YamlNode* shapes = root->isMapping() ? root->find("shapes") : nullptr;
  if (shapes == nullptr || !shapes->isMapping()) {
    return core::failAt(*root, "the chibi profile must be a mapping with 'shapes'");
  }
  ChibiProfile profile;
  for (const core::YamlEntry& entry : shapes->entries()) {
    const auto shape = bodyShapeNamed(entry.key);
    if (!shape || *shape == BodyShape::Unknown || !entry.value.isMapping()) {
      return core::failAt(entry.value,
                          std::format("'{}' is not a body shape with ratios", entry.key));
    }
    ChibiProfile::Shape& read = profile.shapes[*shape];
    for (const core::YamlEntry& field : entry.value.entries()) {
      if (auto done = readShapeField(read, field); !done) {
        return std::unexpected{done.error()};
      }
    }
  }
  return profile;
}

std::string writeChibiProfile(const ChibiProfile& profile) {
  std::string out = "shapes:\n";
  for (const auto& [shape, read] : profile.shapes) {
    out += std::format("  {}:\n    models: {}\n", nameOf(shape), read.models);
    for (const BodyRatio ratio : BodyRatios) {
      if (const auto& range = read[ratio]) {
        out += std::format("    {}: {{low: {:.4f}, median: {:.4f}, high: {:.4f}, samples: {}}}\n",
                           nameOf(ratio), range->low, range->median, range->high, range->samples);
      }
    }
  }
  return out;
}

} // namespace dwe::animation
