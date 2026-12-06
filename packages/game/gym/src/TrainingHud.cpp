#include <TrainingHud.hpp>

#include <cstdint>

namespace dwe::game::gym {

void TrainingHud::tick(GymPorts& ports, const CountRules& count, const GymInput& input) {
  if (countup_.has_value() && !countup_->done()) {
    if (countup_->standing() && (input.confirm || input.cancel)) {
      countup_->finish();
    } else if (countup_->tickFrame()) {
      ports.playSound(count.soundSlot, count.sound);
    }
  }
  if (slots_.has_value()) {
    slots_->tick(ports, input.confirm);
  }
}

void TrainingHud::startSlots(GymPorts& ports, const SlotRules& rules, std::int32_t symbol) {
  if (withSlots_) {
    slots_.emplace(rules, symbol, ports);
  }
}

void TrainingHud::startSpin() {
  if (slots_.has_value()) {
    slots_->startSpin();
  }
}

Award TrainingHud::award(GymPorts& ports, const CountRules& count, const CourseRules& course) {
  // Without the roulette the default rate (TRN_getSlotSessionResult and TRN2_getSlotSessionResult
  // are not asked).
  const std::int32_t tenths = decided() ? *slots_->result() : 0;
  slots_.reset();
  const Award award = ports.award(course, tenths);
  countup_.emplace(count, award.before, award.gains);
  return award;
}

} // namespace dwe::game::gym
