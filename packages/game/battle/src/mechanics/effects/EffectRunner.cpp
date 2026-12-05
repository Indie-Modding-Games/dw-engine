#include <EffectRunner.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "mechanics/effects/EffectInterpreter.hpp"
#include "mechanics/effects/EffectOps.hpp"

namespace dwe::game::battle {

EffectRunner::EffectRunner(EffectSounds& sounds, std::uint32_t seed) : engine_(sounds, seed) {}

std::size_t EffectRunner::load(assets::EffectScript script) {
  EffectSlot slot;
  slot.data = script.data;
  slot.subEffects.resize(script.subEffectCount);
  slot.uvAnims.resize(script.modelObjects);
  slot.objectColors.resize(script.modelObjects);
  slot.script = std::move(script);
  engine_.slots.push_back(std::move(slot));
  const std::size_t index = engine_.slots.size() - 1;
  EffectSlot& loaded = engine_.slots[index];
  if (loaded.subEffects.empty()) {
    // Nothing for its scripts to run as (the original would write past its sub-effects): it never
    // starts.
    loaded.failed = true;
    return index;
  }
  // battle_effect.c: BTL_setupLoadedEFEFile runs the init script from sub-effect 0, with no
  // instance, a few instructions a frame while the slot loads; it has no sounds to time.
  engine_.registers.restart(std::nullopt, std::nullopt);
  EffectInterpreter{engine_}.run(index, loaded.script.initScript);
  return index;
}

std::optional<std::size_t> EffectRunner::start(std::size_t slot, std::optional<FighterId> source,
                                               std::optional<FighterId> target) {
  if (slot >= engine_.slots.size() || engine_.slots[slot].failed) {
    return std::nullopt;
  }
  EffectSlot& effect = engine_.slots[slot];
  effect.hitPending = false;
  effect.hitSinceStart = false;
  effect.hitTargets.clear();
  engine_.registers.restart(source, target);
  effect.tick = -1;
  effect.started.reset();
  EffectInterpreter{engine_}.run(slot, effect.script.startScript);
  effect.started = engine_.registers.activeSection;
  return engine_.registers.activeSection;
}

void EffectRunner::stop(std::size_t slot, std::size_t section) {
  if (slot >= engine_.slots.size() || section >= engine_.slots[slot].subEffects.size()) {
    return;
  }
  EffectSubEffect& subEffect = engine_.slots[slot].subEffects[section];
  subEffect.tick.reset();
  engine_.slots[slot].setFrame(subEffect.instance, FreeFrame);
}

void EffectRunner::tick() {
  engine_.camera.setFixed(false);
  engine_.mapHidden = false;
  EffectRegisters& regs = engine_.registers;
  for (std::size_t slot = 0; slot < engine_.slots.size(); ++slot) {
    EffectSlot& effect = engine_.slots[slot];
    ++effect.tick;
    for (std::size_t index = 0; index < effect.subEffects.size(); ++index) {
      const EffectSubEffect& subEffect = effect.subEffects[index];
      if (!subEffect.tick) {
        continue;
      }
      regs.subEffect = index;
      regs.current = subEffect.instance;
      regs.previous = subEffect.parent;
      effect.setFrame(regs.current, effect.frameOf(regs.current) + 1);
      EffectInterpreter{engine_}.run(slot, *subEffect.tick);
    }
    tickUvAnims(effect);
  }
  // The flight probe draws nothing: its emitters, clouds and flashes would only spend its numbers.
  if (!engine_.probe.on) {
    engine_.fx.tick(engine_.slots, engine_.rolls);
  }
  engine_.sounds.releaseEnded(engine_.slots);
}

void EffectRunner::noteHit(std::size_t slot) {
  if (slot < engine_.slots.size()) {
    engine_.slots[slot].hitPending = true;
  }
}

void EffectRunner::releaseTouch(FighterId fighter) {
  for (EffectSlot& slot : engine_.slots) {
    std::erase(slot.hitTargets, fighter);
  }
}

void EffectRunner::stopAll() {
  engine_.sounds.stopAll();
}

// battle_effect.c: BTL_renderEFEEngine: every sub-effect with a tick script runs its render script.
void EffectRunner::render() {
  engine_.draws.clear();
  EffectRegisters& regs = engine_.registers;
  for (std::size_t slot = 0; slot < engine_.slots.size(); ++slot) {
    for (std::size_t index = 0; index < engine_.slots[slot].subEffects.size(); ++index) {
      const EffectSubEffect& subEffect = engine_.slots[slot].subEffects[index];
      if (!subEffect.tick || !subEffect.render) {
        continue;
      }
      regs.subEffect = index;
      regs.current = subEffect.instance;
      regs.previous = subEffect.parent;
      EffectInterpreter{engine_}.run(slot, *subEffect.render);
    }
  }
  engine_.fx.render(engine_.draws);
}

bool EffectRunner::running(std::size_t slot) const {
  return slot < engine_.slots.size() &&
         std::ranges::any_of(
             engine_.slots[slot].subEffects,
             [](const EffectSubEffect& subEffect) { return subEffect.tick.has_value(); });
}

const EffectPalettes& EffectRunner::palettes(std::size_t slot) const {
  return engine_.slots.at(slot).palettes;
}

} // namespace dwe::game::battle
