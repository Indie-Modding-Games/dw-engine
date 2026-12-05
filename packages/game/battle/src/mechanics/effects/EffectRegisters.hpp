#pragma once

#include <BattleState.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::battle {

// battle_effect.c: BTL_callEFESubroutine pushes the entity cursor with the return point and
// BTL_returnFromEFESubroutine restores it, so a spawn inside the call (which rewinds the cursor)
// does not restart the caller's select_next_target loop.
struct EffectCallFrame {
  std::size_t returnTo = 0; // an instruction index
  std::size_t subEffect = 0;
  std::size_t targetCursor = 0;
};

// The interpreter's registers (battle_effect.c: EFE_SCRIPT_*), valid while a script runs.
struct EffectRegisters {
  std::size_t slot = 0;
  std::size_t subEffect = 0;
  std::optional<std::uint32_t> current;
  std::optional<std::uint32_t> previous;
  std::optional<std::size_t> activeSection;
  std::int32_t value = 0;
  std::vector<std::int32_t> stack;
  std::vector<EffectCallFrame> calls;
  bool aborted = false;
  // The fighter the start's first spawn takes as source and target, and the entity cursor of
  // select_next_target and the hit checks (EFE_TARGET_ENTITY_INDEX).
  std::optional<FighterId> startSource;
  std::optional<FighterId> startTarget;
  std::size_t targetCursor = 0;

  // A script starts as sub-effect 0 with no instance.
  void restart(std::optional<FighterId> source, std::optional<FighterId> target) {
    subEffect = 0;
    current.reset();
    previous.reset();
    activeSection.reset();
    startSource = source;
    startTarget = target;
  }
};

} // namespace dwe::game::battle
