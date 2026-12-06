#pragma once

#include <ClipMotion.hpp>
#include <PartnerFrame.hpp>

#include <cstddef>
#include <cstdint>
#include <utility>

namespace dwe::game::field {

// anim.c: what EntityAnim keeps of the partner's clip under way.
struct PartnerPlaying {
  std::int32_t id = PartnerIdleClip;
  // The clip's frame whose step comes next.
  std::size_t frame = 0;
  // loopCount: the clip repeats forever (0xFF), ends with this pass (1) or has ended its loops
  // (0).
  enum class Loops : std::uint8_t { None, Forever, LastPass } loops = Loops::None;
  // animFlag bit 0: still running.
  bool running = true;
  // animFlag bit 1 (no step at all) and bits 3 to 6 (no step toward one side, 8 << rotation /
  // 1024), set by collisionGrace.
  std::uint8_t held = 0;
  // The step the next frame takes (the momentum the last frame's instructions left).
  assets::RootStep momentum;
  std::uint32_t starts = 0;
};

// The partner's body on the field in the original's integers (anim.c: tickAnimation): where it
// stands, carrying the fraction of a unit as the original does, its facing and the clip it plays,
// whose root motion moves it along its facing (applyRootMomentum).
class PartnerBody {
public:
  explicit PartnerBody(assets::ClipMotions clips) : clips_(std::move(clips)) {}

  void setClips(assets::ClipMotions clips) { clips_ = std::move(clips); }
  // Puts the body at `at` facing `rotation` (4096 a turn), on a whole unit, on its idle clip.
  void place(OriginalPoint at, std::int32_t rotation);
  // anim.c: startAnimation: frame 1, no momentum, animFlag 1 (the grace's bits cleared),
  // loopCount 0, and the location's fraction dropped.
  void start(std::int32_t id);
  // Starts `clip` on its frame `frame` with `fraction` of a unit (1/32768ths) carried on each axis.
  void playFrom(std::int32_t clip, std::size_t frame, OriginalPoint fraction);
  // anim.c: tickAnimation: the step, then the clip's instructions for the frame.
  void tick();

  // Where the clip's next step forward would take it (entityMoveForward; its side part left out),
  // from the location with its fraction.
  [[nodiscard]] OriginalPoint ahead() const;
  // A clip's frames; a clip the model lacks stands for one.
  [[nodiscard]] std::size_t clipLength(std::int32_t id) const;
  [[nodiscard]] OriginalPoint position() const { return position_; }
  [[nodiscard]] auto& rotation(this auto& self) { return self.rotation_; }
  [[nodiscard]] auto& playing(this auto& self) { return self.playing_; }
  [[nodiscard]] PartnerClip clip() const { return {.id = playing_.id, .starts = playing_.starts}; }

private:
  [[nodiscard]] const assets::ClipMotion* motionOf(std::int32_t id) const;
  void step();

  assets::ClipMotions clips_;
  OriginalPoint position_;
  // anim.locX, anim.locZ: the position in 1/32768ths of a unit.
  std::int64_t locX_ = 0;
  std::int64_t locZ_ = 0;
  std::int32_t rotation_ = 0;
  PartnerPlaying playing_;
};

} // namespace dwe::game::field
