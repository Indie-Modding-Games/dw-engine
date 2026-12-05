#pragma once

#include <AudioClip.hpp>

#include <cstdint>

namespace dwe::audio {

// Where a voice is in its clip and how fast it moves: a position in clip frames that steps by the
// pitch and wraps back into the loop.
class ClipCursor {
public:
  void start(const Clip& clip, double step);
  // Forgets the clip; the position stays.
  void clear() { clip_ = nullptr; }

  [[nodiscard]] std::uint16_t lastChannel() const;
  // The channel at the cursor, interpolated between its frame and the next.
  [[nodiscard]] float sample(std::uint16_t channel) const;
  // Moves one mix frame on; false once a clip with no loop has played out.
  [[nodiscard]] bool advance();
  // The clip frame reached; with a loop it wraps back into the loop.
  [[nodiscard]] std::uint64_t playedFrames() const { return static_cast<std::uint64_t>(position_); }

private:
  [[nodiscard]] float sampleAt(std::uint64_t frame, std::uint16_t channel) const;
  [[nodiscard]] std::uint64_t nextFrame(std::uint64_t frame) const;
  void wrapIntoLoop(const ClipLoop& loop);

  const Clip* clip_ = nullptr;
  double position_ = 0.0;
  double step_ = 1.0;
};

} // namespace dwe::audio
