#include "chibi/ChibiYaml.hpp"

#include <CoreNumberText.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <string>
#include <system_error>
#include <utility>

namespace dwe::animation::chibi {

std::unexpected<core::Error> failAt(const core::YamlNode& node, std::string_view problem) {
  return core::fail(std::format("line {}, column {}: {}", node.line(), node.column(), problem));
}

std::optional<float> scalarNumber(const core::YamlNode& node) {
  if (!node.isScalar()) {
    return std::nullopt;
  }
  const std::string& text = node.text();
  const char* last = text.data() + text.size();
  float value = 0.0F;
  const auto parsed = core::fromChars(text.data(), last, value);
  return parsed.ec == std::errc{} && parsed.ptr == last ? std::optional{value} : std::nullopt;
}

float* proportionNamed(ChibiProportions& proportions, std::string_view name) {
  const std::array<std::pair<std::string_view, float*>, 10> named{{
      {"head", &proportions.head},
      {"torso", &proportions.torso},
      {"neck", &proportions.neck},
      {"arm", &proportions.arm},
      {"leg", &proportions.leg},
      {"hand", &proportions.hand},
      {"foot", &proportions.foot},
      {"tail", &proportions.tail},
      {"wing", &proportions.wing},
      {"girth", &proportions.girth},
  }};
  const auto found = std::ranges::find(named, name, &std::pair<std::string_view, float*>::first);
  return found == named.end() ? nullptr : found->second;
}

} // namespace dwe::animation::chibi
