#pragma once

#include <GymRules.hpp>
#include <SlotReels.hpp>

#include <array>
#include <cstdint>
#include <optional>

namespace dwe::game::gym {

class GymPorts;

// The roulette over a course (trn_slots.c: TRN_SLOT_MACHINE): the player stops three reels one
// by one, and the line they show sets the rate of the gains. A hidden assist, rolled per session,
// nudges the stops towards (or away from) a match.
class SlotMachine {
public:
  static constexpr std::size_t Reels = SlotReels::Count;

  // TRN_createSlotMachineBox (TRN2_createSlotMachineBox: the same, with equal reels and assist
  // rolls): `symbol` is the course's own symbol, which pays more. The rules must outlive the
  // machine.
  SlotMachine(const SlotRules& rules, std::int32_t symbol, GymPorts& ports);

  // TRN_startSlotSpin (and TRN2_startSlotSpin): the reels start without a press once the partner
  // is at the machine.
  void startSpin() { autoStart_ = true; }
  // TRN_tickSlotMachine: one frame; `confirm` is the button newly pressed.
  void tick(GymPorts& ports, bool confirm);

  // TRN_getSlotSessionResult (and TRN2_getSlotSessionResult): the rate in tenths once the player
  // saw the line and the box shrank away (TRN_tickSlotSession hands TRN_getSlotMachineResult
  // over then).
  [[nodiscard]] std::optional<std::int32_t> result() const { return result_; }
  // The symbol a reel shows `row` cells below its line (negative: above).
  [[nodiscard]] std::int32_t symbolAt(std::size_t reel, std::int32_t row) const {
    return reels_.symbolAhead(reel, -row);
  }
  // TRN_renderSlotMachine: how far down, in pixels, a reel is drawn from its resting place.
  [[nodiscard]] std::int32_t drawnScroll(std::size_t reel) const {
    return reels_.drawnScroll(reel);
  }
  // Whether the box stands (it grew in and the player has not seen the line through yet).
  [[nodiscard]] bool standing() const { return growing_ == 0 && state_ < 7; }
  // Whether the box shrinks away: the line was seen.
  [[nodiscard]] bool closing() const { return state_ >= 7; }
  // The rate the line paid, once the reels stopped.
  [[nodiscard]] std::optional<std::int32_t> payout() const { return payout_; }

private:
  void spinFrame(GymPorts& ports, bool confirm);

  const SlotRules* rules_;
  SlotReels reels_;
  // 0 waits for the start, 1 to 4 spin with one more reel told to stop each press, 5 shows the
  // line, 6 closes the box, 7 waits for it to shrink away.
  std::int32_t state_ = 0;
  // The frames the box still grows in (the creating frame draws the first), and shrinks in.
  std::int32_t growing_ = 4;
  std::int32_t shrinking_ = 0;
  bool autoStart_ = false;
  std::int32_t resultTimer_ = 0;
  std::optional<std::int32_t> payout_;
  std::optional<std::int32_t> result_;
};

} // namespace dwe::game::gym
