#include "MapPatchObjects.hpp"

#include <AssetsMessages.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::assets {

using core::YamlNode;

namespace {

constexpr std::string_view FramesKey = "frames";
constexpr std::string_view SpriteKey = "sprite";

// The instance with its frames' sprites counted in the map's list.
YamlNode withSpritesFrom(YamlReader& reader, YamlNode instance, std::size_t first,
                         std::size_t added) {
  const YamlNode* frames = instance.find(FramesKey);
  if (frames == nullptr || !frames->isSequence()) {
    return instance;
  }
  YamlNode list = YamlNode::sequence();
  for (YamlNode frame : frames->items()) {
    const YamlNode* sprite = frame.isMapping() ? frame.find(SpriteKey) : nullptr;
    const auto number =
        sprite != nullptr ? core::scalarNumber<std::int32_t>(*sprite) : std::nullopt;
    if (number && *number >= 0) {
      if (std::cmp_greater_equal(*number, added)) {
        reader.fail(*sprite, messages::formatMessage(messages::MapPatchNoSprite, *number, added));
        return instance;
      }
      frame.set(std::string{SpriteKey},
                YamlNode::scalar(std::to_string(static_cast<std::size_t>(*number) + first)));
    }
    list.append(std::move(frame));
  }
  instance.set(std::string{FramesKey}, std::move(list));
  return instance;
}

} // namespace

YamlNode listOf(const YamlNode& parent, std::string_view key) {
  const YamlNode* found = parent.find(key);
  return found != nullptr && found->isSequence() ? *found : YamlNode::sequence();
}

void addRecords(YamlNode& parent, std::string_view key, const YamlNode& added) {
  YamlNode list = listOf(parent, key);
  for (const YamlNode& record : added.items()) {
    list.append(record);
  }
  parent.set(std::string{key}, std::move(list));
}

void addMapObjects(YamlReader& reader, YamlNode& objects, const MapObjectsToAdd& added) {
  YamlNode sprites = listOf(objects, SpritesKey);
  const std::size_t first = sprites.items().size();
  const std::size_t own = added.sprites != nullptr ? added.sprites->items().size() : 0;
  if (added.sprites != nullptr) {
    for (const YamlNode& sprite : added.sprites->items()) {
      sprites.append(sprite);
    }
    objects.set(std::string{SpritesKey}, std::move(sprites));
  }
  if (added.instances != nullptr) {
    YamlNode instances = listOf(objects, InstancesKey);
    for (const YamlNode& instance : added.instances->items()) {
      instances.append(withSpritesFrom(reader, instance, first, own));
    }
    objects.set(std::string{InstancesKey}, std::move(instances));
  }
}

} // namespace dwe::assets
