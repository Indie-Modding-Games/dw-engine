#include <SessionMessages.hpp>
#include <SessionYamlFields.hpp>

#include <format>
#include <utility>

namespace dwe::session {

namespace {

constexpr std::string_view SlotKey = "slot";
constexpr std::string_view SoundKey = "sound";
constexpr std::string_view ItemKey = "item";
constexpr std::string_view CountKey = "count";
constexpr std::string_view FailSoundKey = "fail_sound";
constexpr std::string_view TradeSoundKey = "trade_sound";
constexpr std::string_view MapKey = "map";

std::int32_t fieldAtLeast(assets::YamlReader& reader, const core::YamlNode& parent,
                          std::string_view key, std::int32_t least, std::string_view problem) {
  const core::YamlNode& node = reader.field(parent, key);
  const auto value = reader.integer<std::int32_t>(node);
  if (reader.ok() && value < least) {
    reader.fail(node, messages::formatMessage(problem, key));
  }
  return value;
}

SoundCue readSoundCue(assets::YamlReader& reader, const core::YamlNode& node) {
  return {.slot = nonNegativeField(reader, node, SlotKey),
          .sound = nonNegativeField(reader, node, SoundKey)};
}

} // namespace

std::int32_t nonNegativeField(assets::YamlReader& reader, const core::YamlNode& parent,
                              std::string_view key) {
  return fieldAtLeast(reader, parent, key, 0, messages::NegativeValue);
}

std::int32_t positiveField(assets::YamlReader& reader, const core::YamlNode& parent,
                           std::string_view key) {
  return fieldAtLeast(reader, parent, key, 1, messages::NotPositive);
}

std::int32_t integerInRange(assets::YamlReader& reader, const core::YamlNode& parent,
                            std::string_view key, std::int32_t most) {
  const core::YamlNode& node = reader.field(parent, key);
  const auto value = reader.integer<std::int32_t>(node);
  if (reader.ok() && (value < 0 || value > most)) {
    reader.fail(node, std::format("{} must be from 0 to {}", key, most));
  }
  return value;
}

ShopSounds readShopSounds(assets::YamlReader& reader, const core::YamlNode& root) {
  ShopSounds sounds;
  const core::YamlNode& fail = reader.field(root, FailSoundKey);
  if (reader.expectKeys(fail, FailSoundKey, {SlotKey, SoundKey})) {
    sounds.fail = readSoundCue(reader, fail);
  }
  const core::YamlNode& trade = reader.field(root, TradeSoundKey);
  if (reader.expectKeys(trade, TradeSoundKey, {MapKey, SlotKey, SoundKey})) {
    sounds.tradeMap = reader.text(reader.field(trade, MapKey));
    sounds.trade = readSoundCue(reader, trade);
  }
  return sounds;
}

core::YamlNode itemCountsNode(std::string_view listKey,
                              const std::map<std::string, std::int32_t, std::less<>>& counts) {
  core::YamlNode list = core::YamlNode::sequence();
  for (const auto& [item, count] : counts) {
    core::YamlNode entry = core::YamlNode::mapping();
    entry.set(std::string{ItemKey}, core::YamlNode::scalar(item));
    entry.set(std::string{CountKey}, core::YamlNode::scalar(std::to_string(count)));
    list.append(std::move(entry));
  }
  core::YamlNode root = core::YamlNode::mapping();
  root.set(std::string{listKey}, std::move(list));
  return root;
}

} // namespace dwe::session
