#pragma once

#include <CoreError.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>

#include <concepts>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {

// Reads typed values out of a parsed YAML document. The first problem is kept, with its line and
// column, and every later read returns an empty value, so a reader of a whole document checks for
// an error once at the end instead of after every value.
class YamlReader {
public:
  // Checks that a node is a mapping with exactly these keys: a missing or unknown key is an error,
  // so a misspelt key never goes unnoticed. Returns whether it was.
  bool expectKeys(const core::YamlNode& node, std::string_view what,
                  std::initializer_list<std::string_view> keys);

  // Checks that a node is a mapping whose keys are all among these, and that it has the required
  // ones.
  bool expectKeys(const core::YamlNode& node, std::string_view what,
                  std::initializer_list<std::string_view> required,
                  std::initializer_list<std::string_view> optional);

  // The value of a mapping's key, or an empty scalar (and an error) if it is missing.
  const core::YamlNode& field(const core::YamlNode& mapping, std::string_view key);

  // The items of a sequence, or none (and an error) if the node is not one.
  std::span<const core::YamlNode> sequence(const core::YamlNode& node, std::string_view what);

  // The items of a sequence that must have exactly `count` items.
  std::span<const core::YamlNode> sequence(const core::YamlNode& node, std::string_view what,
                                           std::size_t count);

  // A whole decimal number that fits in T; 0 on error.
  template <std::integral T>
  T integer(const core::YamlNode& node) {
    if constexpr (std::same_as<T, std::uint64_t>) {
      return readUnsigned(node).value_or(0);
    } else {
      const std::optional<std::int64_t> value = readInteger(node);
      if (!value) {
        return T{};
      }
      if (!std::in_range<T>(*value)) {
        fail(node, "the number is out of range");
        return T{};
      }
      return static_cast<T>(*value);
    }
  }

  // A number, or nothing when the node is null.
  template <std::integral T>
  std::optional<T> optionalInteger(const core::YamlNode& node) {
    if (isNull(node)) {
      return std::nullopt;
    }
    return integer<T>(node);
  }

  // The number at a key that a mapping may leave out, or nothing when it is missing or null.
  template <std::integral T>
  std::optional<T> optionalInteger(const core::YamlNode& mapping, std::string_view key) {
    const core::YamlNode* value = mapping.isMapping() ? mapping.find(key) : nullptr;
    if (value == nullptr) {
      return std::nullopt;
    }
    return optionalInteger<T>(*value);
  }

  // A decimal number, whole or with a fraction (tunables such as speeds); 0 on error.
  float number(const core::YamlNode& node);

  // true or false.
  bool boolean(const core::YamlNode& node);

  // The text of a scalar.
  std::string text(const core::YamlNode& node);

  // The text of a scalar, or nothing when the node is null.
  std::optional<std::string> optionalText(const core::YamlNode& node);

  // Whether a node is YAML's null: an unquoted `null` or `~`.
  [[nodiscard]] static bool isNull(const core::YamlNode& node);

  // Records a problem at a node, unless an earlier one is already recorded.
  void fail(const core::YamlNode& at, std::string_view problem);

  // Whether no problem was found.
  [[nodiscard]] bool ok() const { return !error_; }

  // The first problem, prefixed with what was being read.
  [[nodiscard]] core::Error error(std::string_view context) const;

  // The value if no problem was found, otherwise the first problem.
  template <typename T>
  [[nodiscard]] core::Result<T> finish(T value, std::string_view context) const {
    if (error_) {
      return std::unexpected{error(context)};
    }
    return value;
  }

private:
  std::optional<std::int64_t> readInteger(const core::YamlNode& node);
  std::optional<std::uint64_t> readUnsigned(const core::YamlNode& node);
  template <typename T>
  std::optional<T> readWhole(const core::YamlNode& node);

  std::optional<core::Error> error_;
};

// The integer under key of a mapping, 1 or more: a divisor, a limit or a count that 0 would break.
// problem names the key: a message template such as "{} must be 1 or more".
inline std::int32_t positiveInteger(YamlReader& reader, const core::YamlNode& mapping,
                                    std::string_view key, std::string_view problem) {
  const core::YamlNode& value = reader.field(mapping, key);
  const auto number = reader.integer<std::int32_t>(value);
  if (reader.ok() && number < 1) {
    reader.fail(value, core::formatMessage(problem, key));
  }
  return number;
}

// The numbers of the sequence at a key of a mapping, each one as YamlReader::integer reads it.
template <std::integral T>
std::vector<T> integers(YamlReader& reader, const core::YamlNode& mapping, std::string_view key) {
  std::vector<T> values;
  for (const core::YamlNode& item : reader.sequence(reader.field(mapping, key), key)) {
    values.push_back(reader.integer<T>(item));
  }
  return values;
}

// A function that reads the number at a key of one mapping, as YamlReader::integer does:
// `const auto integer = integerFields(reader, row); integer("hp")`.
template <std::integral T = std::int32_t>
[[nodiscard]] auto integerFields(YamlReader& reader, const core::YamlNode& mapping) {
  return [&reader, &mapping](std::string_view key) {
    return reader.integer<T>(reader.field(mapping, key));
  };
}

// A parsed YAML document and the reader of its values.
struct YamlDocument {
  core::YamlNode root;
  YamlReader reader;
};

// Parses a document; a syntax error is prefixed with what was being read (context).
core::Result<YamlDocument> readYamlDocument(std::string_view yaml, std::string_view context);

// The same, and checks that the root is a mapping with these keys (YamlReader::expectKeys).
core::Result<YamlDocument> readYamlDocument(std::string_view yaml, std::string_view context,
                                            std::string_view what,
                                            std::initializer_list<std::string_view> required,
                                            std::initializer_list<std::string_view> optional = {});

} // namespace dwe::assets
