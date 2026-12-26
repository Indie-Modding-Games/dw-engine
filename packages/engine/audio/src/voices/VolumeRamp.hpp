#pragma once

#include <AudioMixing.hpp>

#include <algorithm>

namespace dwe::audio {

constexpr float VolumeStep =
    static_cast<float>(1.0 / (VolumeRampSeconds * static_cast<double>(MixSampleRate)));

// One frame nearer the target, from silence to full in VolumeRampSeconds.
constexpr float rampToward(float now, float target) {
  return now < target ? std::min(target, now + VolumeStep) : std::max(target, now - VolumeStep);
}

} // namespace dwe::audio
