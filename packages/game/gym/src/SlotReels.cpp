#include <CoreLog.hpp>
#include <GymCoursePorts.hpp>
#include <SlotReels.hpp>

#include <algorithm>
#include <cstddef>

namespace dwe::game::gym {

SlotReels::SlotReels(const SlotRules& rules, std::int32_t symbol, Assist assist, GymPorts& ports)
    : rules_(&rules), symbol_(symbol), assist_(assist) {
  for (std::size_t reel = 0; reel < Count; ++reel) {
    reels_.at(reel).position =
        ports.randomBelow(static_cast<std::int32_t>(rules.reels.at(reel).size()));
  }
  core::logDebug("[port:gym] TRN_createSlotMachineBox (trn_slots.c): symbol {}, assist {}", symbol,
                 static_cast<int>(assist));
}

std::int32_t SlotReels::symbolAhead(std::size_t reel, std::int32_t cells) const {
  const auto& strip = rules_->reels.at(reel);
  const auto size = static_cast<std::int32_t>(strip.size());
  // The reel turns towards lower positions, so the cells ahead are the ones before it.
  const std::int32_t index = (((reels_.at(reel).position - cells) % size) + size) % size;
  return strip.at(static_cast<std::size_t>(index));
}

std::int32_t SlotReels::step(std::size_t reel) const {
  // A reel never rests exactly a cell further: it holds one pixel short for a frame.
  const std::int32_t next = reels_.at(reel).scroll + reels_.at(reel).speed;
  return next == rules_->cellPixels ? next - 1 : next;
}

std::int32_t SlotReels::drawnScroll(std::size_t reel) const {
  if (reels_.at(reel).settling) {
    return reels_.at(reel).scroll + rules_->settlePixels;
  }
  return step(reel);
}

void SlotReels::spin() {
  for (Reel& reel : reels_) {
    reel.speed = rules_->spinSpeed;
    reel.stopSteps = 0;
  }
}

bool SlotReels::stopped() const {
  return std::ranges::all_of(reels_, [](const Reel& reel) { return reel.speed == 0; });
}

void SlotReels::spinFrame(GymPorts& ports, std::size_t pressed, bool confirm) {
  for (std::size_t index = 0; index < Count; ++index) {
    Reel& reel = reels_.at(index);
    reel.settling = false;
    reel.scroll = step(index);
    advance(ports, index, pressed);
    if (index == pressed && confirm) {
      chooseStop(index);
    }
    if (step(index) >= rules_->cellPixels && reel.stopSteps <= 0 &&
        (index < pressed || (index == pressed && confirm))) {
      reel.settling = true;
    }
  }
}

void SlotReels::advance(GymPorts& ports, std::size_t index, std::size_t pressed) {
  Reel& reel = reels_.at(index);
  if (reel.scroll < rules_->cellPixels) {
    return;
  }
  reel.scroll -= rules_->cellPixels;
  const auto size = static_cast<std::int32_t>(rules_->reels.at(index).size());
  reel.position = (reel.position + size - 1) % size;
  if (index >= pressed) {
    return;
  }
  if (reel.stopSteps > 0) {
    --reel.stopSteps;
    return;
  }
  reel.scroll = 0;
  reel.speed = 0;
  ports.playSound(rules_->soundSlot, rules_->sounds.stop);
  core::logDebug("[port:gym] TRN_tickSlotMachine (trn_slots.c): reel {} on {}", index,
                 lineSymbol(index));
}

std::int32_t SlotReels::pay(GymPorts& ports) const {
  const std::int32_t first = lineSymbol(0);
  const bool triple = first == lineSymbol(1) && first == lineSymbol(2);
  const SlotPayouts& payouts = rules_->payouts;
  std::int32_t payout = payouts.miss;
  if (!triple) {
    ports.playSound(rules_->soundSlot, rules_->sounds.miss);
  } else if (first == rules_->jackpotSymbol) {
    payout = payouts.jackpot;
    ports.playSound(rules_->soundSlot, rules_->sounds.jackpot);
  } else {
    payout = first == symbol_ ? payouts.ownSymbol : payouts.triple;
    ports.playSound(rules_->soundSlot, rules_->sounds.triple);
  }
  core::logDebug("[port:gym] TRN_tickSlotMachine (trn_slots.c): line {} {} {}, pays {}", first,
                 lineSymbol(1), lineSymbol(2), payout);
  return payout;
}

void SlotReels::aimAtLine(std::size_t reel) {
  // Between two cells the reel still rolls onto the next one.
  reels_.at(reel).target = symbolAhead(reel, reels_.at(reel).scroll == 0 ? 0 : 1);
}

void SlotReels::scanFor(std::size_t reel, std::int32_t target) {
  for (std::int32_t cells = 1; cells <= 2; ++cells) {
    if (symbolAhead(reel, cells) == target) {
      reels_.at(reel).stopSteps = cells - 1;
      reels_.at(reel).target = target;
      return;
    }
  }
  reels_.at(reel).stopSteps = 0;
  reels_.at(reel).target.reset();
}

void SlotReels::chooseStop(std::size_t reel) {
  const std::int32_t jackpot = rules_->jackpotSymbol;
  const std::optional<std::int32_t>& first = reels_.at(0).target;
  switch (reel) {
  case 0:
    switch (assist_) {
    case Assist::None:
      reels_.at(reel).target = symbolAhead(reel, 1);
      break;
    case Assist::Match:
      aimAtLine(reel);
      break;
    case Assist::Jackpot:
      scanFor(reel, jackpot);
      break;
    }
    break;
  case 1:
    switch (assist_) {
    case Assist::None:
      reels_.at(reel).target = symbolAhead(reel, 1);
      break;
    case Assist::Match:
      if (first == jackpot) {
        aimAtLine(reel);
      } else if (first) {
        scanFor(reel, *first);
      }
      break;
    case Assist::Jackpot:
      if (first == jackpot) {
        scanFor(reel, jackpot);
      } else {
        reels_.at(reel).target.reset();
      }
      break;
    }
    break;
  default:
    // The last reel stops where the player pressed, or the assist completes a pair it aimed at.
    // The original pushed a near miss one or two cells past the match (apps/docs/architecture/
    // game-variants.md, «Original bugs»).
    switch (assist_) {
    case Assist::None:
      break;
    case Assist::Match:
      if (first && first == reels_.at(1).target && *first != jackpot) {
        scanFor(reel, *first);
      }
      break;
    case Assist::Jackpot:
      if (first == jackpot && reels_.at(1).target == jackpot) {
        scanFor(reel, jackpot);
      } else {
        reels_.at(reel).target.reset();
      }
      break;
    }
    break;
  }
  core::logDebug("[port:gym] TRN_chooseReelStop (trn_slots.c): reel {}, {} more cells", reel,
                 reels_.at(reel).stopSteps);
}

} // namespace dwe::game::gym
