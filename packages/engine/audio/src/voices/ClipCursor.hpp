#pragma once

#include <AudioClip.hpp>

#include <cstdint>

namespace dwe::audio {

// Where a voice is in its clip and how fast it moves: a position in clip frames that steps by the
// pitch and wraps back into the loop.
class ClipCursor {
public:
  // How a point between two frames is found: a straight line, or the sound chip's filter.
  enum class Filter : std::uint8_t { Linear, Chip };

  void start(const Clip& clip, double step, Filter filter = Filter::Linear);
  // Forgets the clip; the position stays.
  void clear() { clip_ = nullptr; }

  [[nodiscard]] std::uint16_t lastChannel() const;
  // The channel at the cursor, interpolated from the frames around it.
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
  Filter filter_ = Filter::Linear;
};

} // namespace dwe::audio
