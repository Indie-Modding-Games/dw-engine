#include "voices/ClipCursor.hpp"

#include <cmath>

#include "voices/ChipInterpolation.hpp"

namespace dwe::audio {

namespace {

constexpr float SampleScale = 1.0F / 32768.0F;

} // namespace

void ClipCursor::start(const Clip& clip, double step, Filter filter) {
  clip_ = &clip;
  position_ = 0.0;
  step_ = step;
  filter_ = filter;
}

std::uint16_t ClipCursor::lastChannel() const {
  return static_cast<std::uint16_t>(clip_->channels - 1);
}

float ClipCursor::sample(std::uint16_t channel) const {
  const auto frame = static_cast<std::uint64_t>(position_);
  const auto fraction = static_cast<float>(position_ - static_cast<double>(frame));
  const float from = sampleAt(frame, channel);
  const std::uint64_t next = nextFrame(frame);
  const float to = sampleAt(next, channel);
  if (filter_ == Filter::Chip) {
    const float before = frame > 0 ? sampleAt(frame - 1, channel) : 0.0F;
    return chipInterpolate(before, from, to, sampleAt(nextFrame(next), channel), fraction);
  }
  return from + ((to - from) * fraction);
}

bool ClipCursor::advance() {
  position_ += step_;
  if (clip_->loop) {
    wrapIntoLoop(*clip_->loop);
    return true;
  }
  return position_ < static_cast<double>(clip_->frameCount());
}

float ClipCursor::sampleAt(std::uint64_t frame, std::uint16_t channel) const {
  if (frame >= clip_->frameCount()) {
    return 0.0F;
  }
  return static_cast<float>(clip_->pcm[(frame * clip_->channels) + channel]) * SampleScale;
}

std::uint64_t ClipCursor::nextFrame(std::uint64_t frame) const {
  if (clip_->loop && frame + 1 == clip_->loop->start + clip_->loop->length) {
    return clip_->loop->start;
  }
  return frame + 1;
}

void ClipCursor::wrapIntoLoop(const ClipLoop& loop) {
  const auto loopEnd = static_cast<double>(loop.start + loop.length);
  if (position_ < loopEnd) {
    return;
  }
  const auto loopStart = static_cast<double>(loop.start);
  position_ = loopStart + std::fmod(position_ - loopStart, static_cast<double>(loop.length));
  // Rounding can land exactly on the end when the loop starts far into the clip.
  if (position_ >= loopEnd) {
    position_ = loopStart;
  }
}

} // namespace dwe::audio
