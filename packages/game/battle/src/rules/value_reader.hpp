#pragma once

#include <BattleMessages.hpp>
#include <BattleRules.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

namespace dwe::game::battle {

using assets::YamlReader;
using core::YamlNode;

inline constexpr std::int32_t PercentMax = 100;

// Reads the section's values with the checks every kind needs, naming the key in the errors.
class ValueReader {
public:
  explicit ValueReader(YamlReader& reader) : reader_(&reader) {}

  YamlReader& yaml() { return *reader_; }

  bool group(const YamlNode& node, std::string_view what,
             std::initializer_list<std::string_view> keys) {
    return reader_->expectKeys(node, what, keys);
  }

  bool group(const YamlNode& node, std::string_view what,
             std::initializer_list<std::string_view> keys,
             std::initializer_list<std::string_view> optional) {
    return reader_->expectKeys(node, what, keys, optional);
  }

  const YamlNode& field(const YamlNode& node, std::string_view key) {
    return reader_->field(node, key);
  }

  std::int32_t any(const YamlNode& node, std::string_view key) {
    return reader_->integer<std::int32_t>(reader_->field(node, key));
  }

  std::int64_t any64(const YamlNode& node, std::string_view key) {
    return reader_->integer<std::int64_t>(reader_->field(node, key));
  }

  std::int32_t count(const YamlNode& node, std::string_view key) {
    const YamlNode& value = reader_->field(node, key);
    const auto number = reader_->integer<std::int32_t>(value);
    if (reader_->ok() && number < 0) {
      reader_->fail(value, messages::formatMessage(messages::NotNegative, key));
    }
    return number;
  }

  std::int64_t count64(const YamlNode& node, std::string_view key) {
    const YamlNode& value = reader_->field(node, key);
    const auto number = reader_->integer<std::int64_t>(value);
    if (reader_->ok() && number < 0) {
      reader_->fail(value, messages::formatMessage(messages::NotNegative, key));
    }
    return number;
  }

  std::int32_t positive(const YamlNode& node, std::string_view key) {
    const YamlNode& value = reader_->field(node, key);
    const auto number = reader_->integer<std::int32_t>(value);
    if (reader_->ok() && number <= 0) {
      reader_->fail(value, messages::formatMessage(messages::NotPositive, key));
    }
    return number;
  }

  std::int32_t percent(const YamlNode& node, std::string_view key) {
    return percentOf(reader_->field(node, key), key);
  }

  std::int32_t percentOf(const YamlNode& value, std::string_view what) {
    const auto number = reader_->integer<std::int32_t>(value);
    if (reader_->ok() && (number < 0 || number > PercentMax)) {
      reader_->fail(value, messages::formatMessage(messages::NotPercent, what));
    }
    return number;
  }

  std::string text(const YamlNode& node, std::string_view key) {
    return reader_->text(reader_->field(node, key));
  }

  template <std::size_t N>
  std::array<std::int32_t, N> numbers(const YamlNode& node, std::string_view key, bool percents) {
    std::array<std::int32_t, N> values{};
    const std::span<const YamlNode> items = reader_->sequence(reader_->field(node, key), key, N);
    for (std::size_t i = 0; i < items.size(); ++i) {
      values.at(i) = percents ? percentOf(items[i], key) : reader_->integer<std::int32_t>(items[i]);
    }
    return values;
  }

  void ordered(const YamlNode& node, std::string_view low, std::int32_t lowValue,
               std::string_view high, std::int32_t highValue) {
    if (reader_->ok() && lowValue > highValue) {
      reader_->fail(
          node, messages::formatMessage(messages::NotOrdered, messages::SectionText, low, high));
    }
  }

  // The entries of a mapping whose keys are whole numbers, key and value; `notKey` is the message
  // for a key that is not one, and for the node (`what`) when it is not a mapping.
  AffinityMap numberedValues(const YamlNode& node, std::string_view notKey, std::string_view what) {
    AffinityMap values;
    if (!node.isMapping()) {
      reader_->fail(node, messages::formatMessage(notKey, what));
      return values;
    }
    for (const core::YamlEntry& entry : node.entries()) {
      std::int32_t key = 0;
      const char* end = entry.key.data() + entry.key.size();
      const auto parsed = std::from_chars(entry.key.data(), end, key);
      if (parsed.ec != std::errc{} || parsed.ptr != end) {
        reader_->fail(entry.value, messages::formatMessage(notKey, entry.key));
        break;
      }
      values.emplace_back(key, reader_->integer<std::int32_t>(entry.value));
    }
    return values;
  }

private:
  YamlReader* reader_;
};

// folder_rules_reader.cpp: the `folder:` group (apps/docs/architecture/folder-battle.md).
[[nodiscard]] FolderRules readFolder(ValueReader& in, const YamlNode& node);
[[nodiscard]] VersusRules readVersus(ValueReader& in, const YamlNode& node);
[[nodiscard]] CoopScalingRules readCoopScaling(ValueReader& in, const YamlNode& node);
[[nodiscard]] EnemyDifficultyRules readEnemyDifficulty(ValueReader& in, const YamlNode& node);
[[nodiscard]] JoiningRules readJoining(ValueReader& in, const YamlNode& node);
[[nodiscard]] PartnerAiRules readPartnerAi(ValueReader& in, const YamlNode& node);
[[nodiscard]] EnemyAiRules readEnemyAi(ValueReader& in, const YamlNode& node);
[[nodiscard]] HitRules readHit(ValueReader& in, const YamlNode& node);
[[nodiscard]] DamageRules readDamage(ValueReader& in, const YamlNode& node);
[[nodiscard]] StatusRules readStatus(ValueReader& in, const YamlNode& node);
[[nodiscard]] FinisherRules readFinisher(ValueReader& in, const YamlNode& node);
[[nodiscard]] ConditionRules readCondition(ValueReader& in, const YamlNode& node);
[[nodiscard]] EndingRules readEnding(ValueReader& in, const YamlNode& node);
[[nodiscard]] ConsequenceRules readConsequences(ValueReader& in, const YamlNode& node);
[[nodiscard]] RewardRules readRewards(ValueReader& in, const YamlNode& node);

} // namespace dwe::game::battle
