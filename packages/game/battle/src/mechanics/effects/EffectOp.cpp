#include "mechanics/effects/EffectOp.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

namespace dwe::game::battle {

EffectSubEffect& EffectOp::self() const {
  return slot.subEffects[engine.registers.subEffect];
}

std::int32_t EffectOp::instanceAddress(std::int32_t offset) const {
  const std::optional<std::uint32_t>& current = engine.registers.current;
  return current ? static_cast<std::int32_t>(*current) + offset : -1;
}

EffectVector EffectOp::instancePosition() const {
  return slot.vectorAt(instanceAddress(InstancePosition));
}

EffectVector EffectOp::instanceRotation() const {
  return slot.vectorAt(instanceAddress(InstanceRotation));
}

std::int32_t EffectOp::instanceFrame() const {
  return slot.read(instanceAddress(0), assets::EffectWidth::Int32);
}

void EffectOp::draw(EffectShape shape) const {
  engine.draws.push_back({.slot = index, .shape = std::move(shape)});
}

void EffectOp::abort() const {
  engine.registers.aborted = true;
}

bool runEffectOp(std::span<const EffectOpEntry> table, const EffectOp& op, std::string_view name,
                 const EffectArgs& args) {
  const auto entry = std::ranges::find(table, name, &EffectOpEntry::name);
  if (entry == table.end()) {
    return false;
  }
  if (args.size() >= entry->minArgs) {
    entry->run(op, args);
  }
  return true;
}

} // namespace dwe::game::battle
