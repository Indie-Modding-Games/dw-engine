#pragma once

#include <EffectGeometry.hpp>
#include <EffectShapes.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "mechanics/effects/EffectEngine.hpp"
#include "mechanics/effects/EffectSlot.hpp"

namespace dwe::game::battle {

// A sub-op's arguments, in push order.
using EffectArgs = std::vector<std::int32_t>;

// One sub-op as the running script calls it: the slot it runs in and the runner's parts.
struct EffectOp {
  EffectEngine& engine;
  EffectSlot& slot;
  // The slot's index, which its draws carry.
  std::size_t index = 0;

  [[nodiscard]] EffectRegisters& registers() const { return engine.registers; }
  // The running sub-effect.
  [[nodiscard]] EffectSubEffect& self() const;
  // An offset into the running instance (EfeInstance), -1 without one.
  [[nodiscard]] std::int32_t instanceAddress(std::int32_t offset) const;
  // The running instance's place (EfeInstance transform position).
  [[nodiscard]] EffectVector instancePosition() const;
  [[nodiscard]] EffectVector instanceRotation() const;
  [[nodiscard]] std::int32_t instanceFrame() const;
  void draw(EffectShape shape) const;
  // Ends the running script: the sub-op found nothing to run on (EFE_SCRIPT_PTR = NULL).
  void abort() const;
};

// A sub-op by name: what it runs and the arguments it needs (with fewer it does nothing).
struct EffectOpEntry {
  std::string_view name;
  void (*run)(const EffectOp& op, const EffectArgs& args) = nullptr;
  std::size_t minArgs = 0;
};

// Runs the entry named `name`; false when the table has none.
bool runEffectOp(std::span<const EffectOpEntry> table, const EffectOp& op, std::string_view name,
                 const EffectArgs& args);

} // namespace dwe::game::battle
