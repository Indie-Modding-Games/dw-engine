#include <CoreAssert.hpp>
#include <Inventory.hpp>

#include <algorithm>
#include <utility>

#include "messages.hpp"

namespace dwe::game::inventory {

namespace {

std::span<std::optional<Stack>> usableSlots(InventoryState& state) {
  return std::span{state.slots}.first(static_cast<std::size_t>(state.slotCount));
}

bool contains(const std::vector<std::int32_t>& values, std::int32_t value) {
  return std::ranges::find(values, value) != values.end();
}

} // namespace

Inventory::Inventory(InventoryRules rules, std::unique_ptr<StackingRule> stacking)
    : rules_(std::move(rules)), stacking_(std::move(stacking)) {
  state_ = {.slots =
                std::vector<std::optional<Stack>>(static_cast<std::size_t>(rules_.bag.maxSlots)),
            .slotCount = rules_.bag.newGameSlots,
            .money = rules_.bag.newGameMoney};
}

void Inventory::setRules(InventoryRules rules, std::unique_ptr<StackingRule> stacking) {
  rules_ = std::move(rules);
  stacking_ = std::move(stacking);
  state_.slots.resize(static_cast<std::size_t>(rules_.bag.maxSlots));
  state_.money = std::min(state_.money, rules_.maxMoney);
  if (!contains(rules_.bag.slotCounts, state_.slotCount)) {
    state_.slotCount = std::min(state_.slotCount, rules_.bag.maxSlots);
  }
}

std::span<const std::optional<Stack>> Inventory::slots() const {
  return std::span{state_.slots}.first(static_cast<std::size_t>(state_.slotCount));
}

core::Result<void> Inventory::restore(InventoryState state) {
  if (std::cmp_not_equal(state.slots.size(), rules_.bag.maxSlots)) {
    return core::fail(
        messages::formatMessage(messages::SaveSlotCount, state.slots.size(), rules_.bag.maxSlots));
  }
  if (!contains(rules_.bag.slotCounts, state.slotCount)) {
    return core::fail(messages::formatMessage(messages::NotASlotCount, state.slotCount));
  }
  if (state.money < 0 || state.money > rules_.maxMoney) {
    return core::fail(messages::formatMessage(messages::SaveMoney, rules_.maxMoney));
  }
  for (const std::optional<Stack>& slot : state.slots) {
    if (slot && (slot->count < 1 || slot->count > rules_.bag.maxStack)) {
      return core::fail(messages::formatMessage(messages::SaveStack, rules_.bag.maxStack));
    }
  }
  state_ = std::move(state);
  return {};
}

AddResult Inventory::add(assets::ItemHandle item, std::int32_t count) {
  return stacking_->add(usableSlots(state_), item, count, rules_.bag.maxStack);
}

AddResult Inventory::addTo(std::span<std::optional<Stack>> slots, assets::ItemHandle item,
                           std::int32_t count) const {
  return stacking_->add(slots, item, count, rules_.bag.maxStack);
}

bool Inventory::hasRoomFor(assets::ItemHandle item) const {
  std::vector<std::optional<Stack>> trial{slots().begin(), slots().end()};
  return addTo(trial, item, 1).added > 0;
}

std::int32_t Inventory::countOf(assets::ItemHandle item) const {
  for (const std::optional<Stack>& slot : slots()) {
    if (slot && slot->item == item) {
      return slot->count;
    }
  }
  return 0;
}

std::int32_t Inventory::totalOf(assets::ItemHandle item) const {
  std::int32_t total = 0;
  for (const std::optional<Stack>& slot : slots()) {
    if (slot && slot->item == item) {
      total += slot->count;
    }
  }
  return total;
}

void Inventory::remove(assets::ItemHandle item, std::int32_t count) {
  for (std::optional<Stack>& slot : usableSlots(state_)) {
    if (!slot || slot->item != item) {
      continue;
    }
    if (count < slot->count) {
      slot->count -= count;
    } else {
      slot.reset();
    }
  }
}

void Inventory::rearrange(std::span<const std::optional<Stack>> usable) {
  std::ranges::copy(usable, usableSlots(state_).begin());
}

core::Result<void> Inventory::setSlotCount(std::int32_t count) {
  if (!contains(rules_.bag.slotCounts, count)) {
    return core::fail(messages::formatMessage(messages::NotASlotCount, count));
  }
  state_.slotCount = count;
  return {};
}

void Inventory::addMoney(std::int32_t amount) {
  state_.money = std::min(state_.money + amount, rules_.maxMoney);
}

void Inventory::spendMoney(std::int32_t amount) {
  state_.money = std::max(state_.money - amount, 0);
}

core::Result<Inventory> inventoryFromRuleset(const ruleset::Ruleset& ruleset) {
  auto section = ruleset.requireSection(SectionName);
  if (!section) {
    return std::unexpected{section.error()};
  }
  auto rules = parseInventoryRules(**section);
  if (!rules) {
    return std::unexpected{rules.error()};
  }
  auto stacking = stackingRules().create(**section, StackingPath);
  if (!stacking) {
    return std::unexpected{stacking.error()};
  }
  return Inventory{std::move(*rules), std::move(*stacking)};
}

} // namespace dwe::game::inventory
