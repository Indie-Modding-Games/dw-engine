#include "ItemsSetAside.hpp"

#include <dwe/assets/yaml_reader.hpp>
#include <dwe/core/log.hpp>
#include <dwe/session/inventory_adapter.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace dwe::session {
namespace {

using assets::YamlReader;
using core::YamlNode;
using game::inventory::DroppedStack;

constexpr std::string_view StacksKey = "stacks";
constexpr std::string_view ItemKey = "item";
constexpr std::string_view CountKey = "count";

} // namespace

core::Result<YamlNode> ItemsSetAside::write() const {
  YamlNode stacks = YamlNode::sequence();
  for (const DroppedStack& stack : stacks_) {
    YamlNode entry = YamlNode::mapping();
    entry.set(std::string{ItemKey}, YamlNode::scalar(stack.item, YamlNode::ScalarStyle::Quoted));
    entry.set(std::string{CountKey}, YamlNode::scalar(std::to_string(stack.count)));
    stacks.append(std::move(entry));
  }
  YamlNode root = YamlNode::mapping();
  root.set(std::string{StacksKey}, std::move(stacks));
  return root;
}

core::Result<void> ItemsSetAside::read(const YamlNode& state) {
  YamlReader reader;
  std::vector<DroppedStack> saved;
  if (reader.expectKeys(state, ItemsSetAsideName, {StacksKey})) {
    for (const YamlNode& entry : reader.sequence(reader.field(state, StacksKey), StacksKey)) {
      if (reader.expectKeys(entry, StacksKey, {ItemKey, CountKey})) {
        saved.push_back({.item = reader.text(reader.field(entry, ItemKey)),
                         .count = reader.integer<std::int32_t>(reader.field(entry, CountKey))});
      }
    }
  }
  auto read = reader.finish(std::move(saved), std::string{ItemsSetAsideName});
  if (!read) {
    return std::unexpected{read.error()};
  }
  for (const DroppedStack& stack : *read) {
    giveBack(stack);
  }
  return {};
}

void ItemsSetAside::giveBack(const DroppedStack& stack) {
  const std::optional<assets::ItemHandle> item = adapter_->items().handleOf(stack.item);
  if (!item || stack.count <= 0) {
    stacks_.push_back(stack);
    return;
  }
  const auto added = adapter_->inventory().add(*item, stack.count);
  core::logInfo("inventory: item '{}' is back: {} of {} in the bag", stack.item, added.added,
                stack.count);
  if (added.added < stack.count) {
    stacks_.push_back({.item = stack.item, .count = stack.count - added.added});
  }
}

} // namespace dwe::session
