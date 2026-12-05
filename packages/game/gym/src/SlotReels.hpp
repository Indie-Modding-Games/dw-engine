#pragma once

#include <GymRules.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace dwe::game::gym {

class GymPorts;

// The roulette's three reels (trn_slots.c: TRN_SLOT_MACHINE): they spin, stop one by one where
// the player pressed, nudged by a hidden assist towards (or away from) a match, and pay the line
// they show.
class SlotReels {
public:
  enum class Assist : std::uint8_t { None, Match, Jackpot };
  static constexpr std::size_t Count = 3;

  // Each reel starts on a random cell. The rules must outlive the reels.
  SlotReels(const SlotRules& rules, std::int32_t symbol, Assist assist, GymPorts& ports);

  // All reels at full speed, none told to stop yet.
  void spin();
  // One frame of the spin: the reels before `pressed` were told to stop; `pressed` stops on this
  // `confirm`.
  void spinFrame(GymPorts& ports, std::size_t pressed, bool confirm);
  [[nodiscard]] bool stopped() const;
  // The symbol `cells` ahead of a reel's line (negative: behind).
  [[nodiscard]] std::int32_t symbolAhead(std::size_t reel, std::int32_t cells) const;
  [[nodiscard]] std::int32_t lineSymbol(std::size_t reel) const { return symbolAhead(reel, 0); }
  // TRN_renderSlotMachine: how far down, in pixels, a reel is drawn from its resting place.
  [[nodiscard]] std::int32_t drawnScroll(std::size_t reel) const;
  // The rate the line pays, with its sound; the course's own symbol pays more.
  std::int32_t pay(GymPorts& ports) const;

private:
  struct Reel {
    std::int32_t position = 0;
    std::int32_t scroll = 0;
    // In pixels per frame.
    std::int32_t speed = 0;
    std::int32_t stopSteps = 0;
    bool settling = false;
    // The symbol the assist aims the reel at; none when it gave up on the reel.
    std::optional<std::int32_t> target;
  };

  // The reel rolls on; one told to stop does once its stop steps run out.
  void advance(GymPorts& ports, std::size_t reel, std::size_t pressed);
  // TRN_chooseReelStop (and TRN2_chooseReelStop): where the reel the player just stopped settles.
  void chooseStop(std::size_t reel);
  // Aims the reel at `target` when it is one or two cells away; otherwise gives up on the reel.
  void scanFor(std::size_t reel, std::int32_t target);
  // Aims the reel at the symbol it stops on now.
  void aimAtLine(std::size_t reel);
  [[nodiscard]] std::int32_t step(std::size_t reel) const;

  const SlotRules* rules_;
  std::int32_t symbol_;
  Assist assist_;
  std::array<Reel, Count> reels_{};
};

} // namespace dwe::game::gym
