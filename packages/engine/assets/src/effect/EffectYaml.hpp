#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>

#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

// How script.yaml writes the numbers and fields of an effect script (dwx: efeScriptToYaml).
namespace dwe::assets::effect {

inline constexpr int HexBase = 16;
inline constexpr int DecimalBase = 10;

template <typename T>
std::optional<T> parseNumber(std::string_view text, int base) {
  T value{};
  const auto [last, error] = std::from_chars(text.data(), text.data() + text.size(), value, base);
  if (error != std::errc{} || last != text.data() + text.size()) {
    return std::nullopt;
  }
  return value;
}

// "0x0724" or a plain number.
std::optional<std::int64_t> parseInteger(std::string_view text);

// The scalar at a key of a mapping; the error names the line.
core::Result<std::string> textOf(const core::YamlNode& node, std::string_view key);

core::Result<std::int64_t> integerOf(const core::YamlNode& node, std::string_view key);

} // namespace dwe::assets::effect
