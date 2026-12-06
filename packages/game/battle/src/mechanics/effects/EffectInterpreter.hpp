#pragma once

#include <EffectScript.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

#include "mechanics/effects/EffectEngine.hpp"
#include "mechanics/effects/EffectSlot.hpp"

namespace dwe::game::battle {

// battle_effect.c: BTL_runEFEScript: runs a script of a slot over the engine's registers.
class EffectInterpreter {
public:
  explicit EffectInterpreter(EffectEngine& engine) : engine_(engine) {}

  void run(std::size_t slot, std::uint32_t script);

private:
  std::optional<std::size_t> step(EffectSlot& slot, std::size_t at);
  std::optional<std::size_t> returnFrom();
  std::optional<std::size_t> spawn(EffectSlot& slot, const assets::EffectInstruction& in,
                                   std::size_t next);
  void subOp(EffectSlot& slot, const assets::EffectInstruction& in);
  [[nodiscard]] std::int32_t address(const assets::EffectVariable& variable) const;
  std::int32_t pop();

  EffectEngine& engine_;
};

} // namespace dwe::game::battle
