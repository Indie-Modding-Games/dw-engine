#include "script/ListingOperands.hpp"

#include <yaml/yaml_values.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#include "../messages.hpp"
#include "listing_vocabulary.hpp"

namespace dwe::formats::script::listing_read {

using core::YamlNode;

namespace {

constexpr std::string_view LabelPrefix = "l_";
constexpr std::string_view HexPrefix = "0x";
constexpr int HexBase = 16;
constexpr int DecimalBase = 10;

std::optional<std::uint32_t> parseUnsigned(std::string_view text, int base) {
  if (text.empty()) {
    return std::nullopt;
  }
  std::uint32_t value = 0;
  const char* last = text.data() + text.size();
  const auto parsed = std::from_chars(text.data(), last, value, base);
  return parsed.ec == std::errc{} && parsed.ptr == last ? std::optional{value} : std::nullopt;
}

// A number as the listing writes it: 0x-prefixed hex or decimal.
std::optional<std::uint32_t> parseNumber(std::string_view text) {
  if (text.starts_with(HexPrefix)) {
    return parseUnsigned(text.substr(HexPrefix.size()), HexBase);
  }
  return parseUnsigned(text, DecimalBase);
}

// A number as the listing writes it, with a minus sign for a negative operand.
std::optional<std::int32_t> parseSigned(std::string_view text) {
  const bool negative = text.starts_with('-');
  const auto magnitude = parseNumber(negative ? text.substr(1) : text);
  if (!magnitude ||
      *magnitude > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())) {
    return std::nullopt;
  }
  const auto value = static_cast<std::int32_t>(*magnitude);
  return negative ? -value : value;
}

std::optional<std::int32_t> wordIndex(std::span<const std::string_view> words,
                                      std::string_view text) {
  const auto found = std::ranges::find(words, text);
  return found == words.end() ? std::nullopt
                              : std::optional{static_cast<std::int32_t>(found - words.begin())};
}

// An operand, read the way scriptToYaml writes its kind: a label, an entity's word or number, a
// comparison's word (in an IF entry) or a number.
core::Result<std::int32_t> readOperand(const YamlNode& mapping, const OperandField& field,
                                       bool inCondition, std::size_t index) {
  const YamlNode* node = mapping.find(field.name);
  if (node == nullptr || !node->isScalar()) {
    return core::fail(messages::formatMessage(messages::ListingMissingKey, index, field.name));
  }
  const std::string_view text = node->text();
  if (field.kind == ArgumentKind::Label) {
    const auto label = parseLabel(*node);
    return label ? core::Result<std::int32_t>{static_cast<std::int32_t>(*label)}
                 : std::unexpected{label.error()};
  }
  if (field.kind == ArgumentKind::Entity && text == vocabulary::TamerName) {
    return vocabulary::PlayerEntity;
  }
  if (field.kind == ArgumentKind::Entity && text == vocabulary::PartnerName) {
    return vocabulary::PartnerEntity;
  }
  if (inCondition && field.name == vocabulary::CompareKey) {
    if (const auto compare = wordIndex(vocabulary::CompareNames, text)) {
      return *compare;
    }
  }
  const auto value = parseSigned(text);
  if (!value) {
    return core::fail(messages::formatMessage(messages::ListingBadNumber, index, field.name, text));
  }
  return *value;
}

// The position in `words` of the word under `key`.
core::Result<std::int32_t> readWord(const YamlNode& node, std::string_view key,
                                    std::span<const std::string_view> words, std::size_t index) {
  const YamlNode* word = node.find(key);
  const std::string_view text =
      word != nullptr && word->isScalar() ? std::string_view{word->text()} : "";
  const auto position = wordIndex(words, text);
  if (!position) {
    return core::fail(messages::formatMessage(messages::ListingBadWord, index, key, text));
  }
  return *position;
}

core::Result<Combine> readCombine(const YamlNode& entry, std::size_t index) {
  if (entry.find(vocabulary::CombineKey) == nullptr) {
    return Combine::Replace;
  }
  constexpr std::array<std::string_view, 2> Words = {vocabulary::AndName, vocabulary::OrName};
  const auto word = readWord(entry, vocabulary::CombineKey, Words, index);
  if (!word) {
    return std::unexpected{word.error()};
  }
  return Words.at(static_cast<std::size_t>(*word)) == vocabulary::AndName ? Combine::And
                                                                          : Combine::Or;
}

// What sets the low bits of an entry's code besides its test: whether a trigger test is for a clear
// trigger, or a variable test's comparison.
core::Result<std::uint8_t> readVariant(const YamlNode& entry, ConditionTest test,
                                       std::size_t index) {
  if (test == ConditionTest::Trigger) {
    const YamlNode* clear = entry.find(vocabulary::ClearKey);
    return clear != nullptr && clear->isScalar() && clear->text() == yaml::TrueText
               ? vocabulary::ClearBit
               : std::uint8_t{0};
  }
  if (test != ConditionTest::Pstat) {
    return std::uint8_t{0};
  }
  const auto word = readWord(entry, vocabulary::CompareKey, vocabulary::CompareNames, index);
  if (!word) {
    return std::unexpected{word.error()};
  }
  return static_cast<std::uint8_t>(*word);
}

core::Result<Condition> readCondition(const YamlNode& entry, std::size_t index) {
  const YamlNode* name = entry.find(vocabulary::TestKey);
  const std::string_view text =
      name != nullptr && name->isScalar() ? std::string_view{name->text()} : "";
  const auto test = std::ranges::find(vocabulary::Tests, text, [](ConditionTest candidate) {
    return vocabulary::testInfo(candidate).name;
  });
  if (test == vocabulary::Tests.end()) {
    return core::fail(messages::formatMessage(messages::ListingUnknownTest, index, text));
  }
  const auto combine = readCombine(entry, index);
  const auto variant = combine ? readVariant(entry, *test, index) : core::Result<std::uint8_t>{0};
  auto arguments = variant ? readArguments(entry, conditionOperands(*test), true, index)
                           : core::Result<std::vector<Argument>>{};
  if (!combine) {
    return std::unexpected{combine.error()};
  }
  if (!variant) {
    return std::unexpected{variant.error()};
  }
  if (!arguments) {
    return std::unexpected{arguments.error()};
  }
  std::uint32_t code = vocabulary::entryCode(*test, *variant, *combine);
  if (entry.find(vocabulary::CodeKey) != nullptr) {
    const auto written = readNumber(entry, vocabulary::CodeKey, index);
    if (!written) {
      return std::unexpected{written.error()};
    }
    code = *written;
  }
  return Condition{.code = static_cast<std::uint8_t>(code),
                   .test = *test,
                   .combine = *combine,
                   .arguments = std::move(*arguments),
                   .species = {}};
}

} // namespace

core::Result<std::uint32_t> parseLabel(const YamlNode& node) {
  const std::string_view text =
      node.isScalar() ? std::string_view{node.text()} : std::string_view{};
  const auto offset = text.starts_with(LabelPrefix)
                          ? parseUnsigned(text.substr(LabelPrefix.size()), HexBase)
                          : std::nullopt;
  if (!offset) {
    return core::fail(messages::formatMessage(messages::ListingBadLabel, text));
  }
  return *offset;
}

core::Result<std::uint32_t> readNumber(const YamlNode& mapping, std::string_view key,
                                       std::size_t index) {
  const YamlNode* node = mapping.find(key);
  if (node == nullptr || !node->isScalar()) {
    return core::fail(messages::formatMessage(messages::ListingMissingKey, index, key));
  }
  const auto value = parseNumber(node->text());
  if (!value) {
    return core::fail(
        messages::formatMessage(messages::ListingBadNumber, index, key, node->text()));
  }
  return *value;
}

core::Result<std::vector<std::uint32_t>> readLabels(const YamlNode* list) {
  std::vector<std::uint32_t> labels;
  if (list == nullptr) {
    return labels;
  }
  for (const YamlNode& item : list->items()) {
    const auto label = parseLabel(item);
    if (!label) {
      return std::unexpected{label.error()};
    }
    labels.push_back(*label);
  }
  return labels;
}

core::Result<std::vector<Argument>> readArguments(const YamlNode& node,
                                                  std::span<const OperandField> fields,
                                                  bool inCondition, std::size_t index) {
  std::vector<Argument> arguments;
  for (const OperandField& field : fields) {
    const auto value = readOperand(node, field, inCondition, index);
    if (!value) {
      return std::unexpected{value.error()};
    }
    arguments.push_back({.name = field.name, .kind = field.kind, .value = *value});
  }
  return arguments;
}

core::Result<std::vector<Condition>> readConditions(const YamlNode* list, std::size_t index) {
  std::vector<Condition> conditions;
  if (list == nullptr) {
    return conditions;
  }
  for (const YamlNode& entry : list->items()) {
    auto condition = readCondition(entry, index);
    if (!condition) {
      return std::unexpected{condition.error()};
    }
    conditions.push_back(std::move(*condition));
  }
  return conditions;
}

} // namespace dwe::formats::script::listing_read
