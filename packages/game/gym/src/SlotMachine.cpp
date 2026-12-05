#include <CoreLog.hpp>
#include <GrowingBox.hpp>
#include <GymCoursePorts.hpp>
#include <SlotMachine.hpp>

#include <algorithm>
#include <cstddef>

namespace dwe::game::gym {

namespace {

SlotReels::Assist rollAssist(const SlotRules& rules, GymPorts& ports) {
  const std::int32_t roll = ports.randomBelow(static_cast<std::int32_t>(rules.assistByRoll.size()));
  return static_cast<SlotReels::Assist>(rules.assistByRoll.at(static_cast<std::size_t>(roll)));
}

} // namespace

SlotMachine::SlotMachine(const SlotRules& rules, std::int32_t symbol, GymPorts& ports)
    : rules_(&rules), reels_(rules, symbol, rollAssist(rules, ports), ports) {}

void SlotMachine::tick(GymPorts& ports, bool confirm) {
  // ui.c: tickUIBox: the box's tick runs once it stands, after the frames it grows in.
  if (growing_ > 0) {
    --growing_;
    return;
  }
  switch (state_) {
  case 0:
    if (confirm || autoStart_) {
      state_ = 1;
      reels_.spin();
      ports.playSound(rules_->soundSlot, rules_->sounds.start);
      core::logDebug("[port:gym] TRN_tickSlotMachine (trn_slots.c): spin");
    }
    break;
  case 1:
  case 2:
  case 3:
  case 4:
    spinFrame(ports, confirm);
    break;
  case 5:
    if (resultTimer_ == 0) {
      payout_ = reels_.pay(ports);
    } else if (resultTimer_ >= rules_->resultFrames || confirm) {
      state_ = 6;
    }
    ++resultTimer_;
    break;
  case 6:
    // The box shrinks back into the sign and the "Slot Game" textbox closes (closeBox(0)); the
    // session hands the rate over once the box is gone (TRN_tickSlotSession: UI_BOX_DATA[3]).
    ports.closeTextbox();
    shrinking_ = GrowingBox::Frames;
    state_ = 7;
    core::logDebug("[port:gym] TRN_tickSlotMachine (trn_slots.c): state 6, box and textbox closed");
    break;
  default:
    if (--shrinking_ <= 0) {
      result_ = payout_;
    }
    break;
  }
}

void SlotMachine::spinFrame(GymPorts& ports, bool confirm) {
  // The reels before this one were told to stop; this one stops on this press.
  reels_.spinFrame(ports, static_cast<std::size_t>(state_ - 1), confirm);
  if (state_ < 4 && confirm) {
    ports.playSound(rules_->soundSlot, rules_->sounds.press);
    ++state_;
  }
  if (reels_.stopped()) {
    resultTimer_ = 0;
    ++state_;
  }
}

} // namespace dwe::game::gym
