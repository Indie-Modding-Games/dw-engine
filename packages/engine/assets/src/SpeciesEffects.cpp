#include <SpeciesEffects.hpp>

#include <cstddef>
#include <span>
#include <string_view>
#include <utility>

namespace dwe::assets {

namespace {

using core::YamlNode;

constexpr std::string_view EffectsLikeKey = "like";
constexpr std::string_view EffectOriginsKey = "origins";
constexpr std::string_view EffectOriginKey = "origin";
constexpr std::string_view EffectAlwaysKey = "always";
constexpr std::string_view MoveFromKey = "from";
constexpr std::string_view MoveToKey = "to";
constexpr std::size_t EffectPointValues = 4;

std::int16_t effectJointOf(YamlReader& reader, const YamlNode& node) {
  const auto joint = reader.integer<std::int16_t>(node);
  if (reader.ok() && joint < 0) {
    reader.fail(node, "a joint is 0 or more");
  }
  return joint;
}

EffectPoint readEffectPoint(YamlReader& reader, const YamlNode& node, std::string_view what) {
  EffectPoint point;
  const std::span<const YamlNode> values = reader.sequence(node, what, EffectPointValues);
  if (values.size() != EffectPointValues) {
    return point;
  }
  point.bone = effectJointOf(reader, values[0]);
  for (std::size_t axis = 0; axis < point.offset.size(); ++axis) {
    point.offset.at(axis) = reader.integer<std::int16_t>(values[axis + 1]);
  }
  return point;
}

EffectPointMove readPointMove(YamlReader& reader, const YamlNode& node) {
  EffectPointMove move;
  if (!reader.expectKeys(node, EffectOriginsKey, {MoveFromKey, MoveToKey})) {
    return move;
  }
  const YamlNode& from = reader.field(node, MoveFromKey);
  if (from.isSequence() && from.items().size() == 1) {
    move.bone = effectJointOf(reader, from.items().front());
  } else {
    const EffectPoint point = readEffectPoint(reader, from, MoveFromKey);
    move.bone = point.bone;
    move.offset = point.offset;
  }
  move.to = readEffectPoint(reader, reader.field(node, MoveToKey), MoveToKey);
  return move;
}

YamlNode pointNode(std::int16_t bone, const std::array<std::int16_t, 3>* offset) {
  YamlNode list = YamlNode::sequence();
  list.append(YamlNode::scalar(std::to_string(bone)));
  if (offset != nullptr) {
    for (const std::int16_t value : *offset) {
      list.append(YamlNode::scalar(std::to_string(value)));
    }
  }
  return list;
}

} // namespace

SpeciesEffects readSpeciesEffects(YamlReader& reader, const YamlNode& node) {
  SpeciesEffects effects;
  if (!reader.expectKeys(node, "effects", {},
                         {EffectsLikeKey, EffectOriginsKey, EffectOriginKey, EffectAlwaysKey})) {
    return effects;
  }
  if (const YamlNode* like = node.find(EffectsLikeKey)) {
    effects.like = reader.text(*like);
  }
  if (const YamlNode* origins = node.find(EffectOriginsKey)) {
    for (const YamlNode& move : reader.sequence(*origins, EffectOriginsKey)) {
      effects.origins.push_back(readPointMove(reader, move));
    }
  }
  if (const YamlNode* origin = node.find(EffectOriginKey)) {
    effects.origin = readEffectPoint(reader, *origin, EffectOriginKey);
  }
  if (const YamlNode* always = node.find(EffectAlwaysKey)) {
    effects.always = reader.boolean(*always);
  }
  return effects;
}

YamlNode speciesEffectsNode(const SpeciesEffects& effects) {
  YamlNode node = YamlNode::mapping();
  if (!effects.like.empty()) {
    node.set(std::string{EffectsLikeKey},
             YamlNode::scalar(effects.like, YamlNode::ScalarStyle::Quoted));
  }
  if (!effects.origins.empty()) {
    YamlNode origins = YamlNode::sequence();
    for (const EffectPointMove& move : effects.origins) {
      YamlNode entry = YamlNode::mapping();
      entry.set(std::string{MoveFromKey},
                pointNode(move.bone, move.offset ? &*move.offset : nullptr));
      entry.set(std::string{MoveToKey}, pointNode(move.to.bone, &move.to.offset));
      origins.append(std::move(entry));
    }
    node.set(std::string{EffectOriginsKey}, std::move(origins));
  }
  if (effects.origin) {
    node.set(std::string{EffectOriginKey},
             pointNode(effects.origin->bone, &effects.origin->offset));
  }
  if (effects.always) {
    node.set(std::string{EffectAlwaysKey}, YamlNode::scalar("true"));
  }
  return node;
}

} // namespace dwe::assets
