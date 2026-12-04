#include "chip_reverb.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace dwe::audio {

namespace {

// A chip register as a gain: the signed 16-bit value over 0x8000.
constexpr float volume(std::uint16_t value) {
  return static_cast<float>(static_cast<std::int16_t>(value)) / 32768.0F;
}

// A chip address register as an offset in 16-bit samples: it counts 8-byte units.
constexpr std::int32_t address(std::uint16_t value) {
  return static_cast<std::int32_t>(value) * 4;
}

// The buffer address each side of a pair of reflections writes, and the one it reads from.
struct Reflection {
  std::int32_t leftTarget = 0;
  std::int32_t rightTarget = 0;
  std::int32_t leftSource = 0;
  std::int32_t rightSource = 0;
};

// The first stage: the input is mixed with the walls' reflections into the buffer.
struct Reflections {
  float vIir = volume(0x70F0);
  float vWall = volume(0xB4C0);
  Reflection same{.leftTarget = address(0x0904),
                  .rightTarget = address(0x076B),
                  .leftSource = address(0x076C),
                  .rightSource = address(0x05ED)};
  // Each side reads the other side's displaced address.
  Reflection diff{.leftTarget = address(0x05EC),
                  .rightTarget = address(0x042E),
                  .leftSource = address(0x0265),
                  .rightSource = address(0x042F)};
};

// The second stage: four combs read from the buffer, each with its gain and an address per side.
struct Combs {
  std::array<float, 4> gain{volume(0x4FA8), volume(0xBCE0), volume(0x4510), volume(0xBEF0)};
  std::array<std::int32_t, 4> left{address(0x0824), address(0x07A2), address(0x050F),
                                   address(0x0462)};
  std::array<std::int32_t, 4> right{address(0x065F), address(0x0616), address(0x0305),
                                    address(0x02B7)};
};

// One all-pass filter: its delay and gain, and the address each side writes.
struct AllPassStage {
  std::int32_t delay = 0;
  float gain = 0.0F;
  std::int32_t leftTarget = 0;
  std::int32_t rightTarget = 0;
};

// The registers of the studio preset of medium size (libspu's STUDIO_B), in the order of the
// chip's reverb registers, 1F801DC0h onwards, grouped by the stage of the formula they feed; the
// public description of the chip lists them.
struct Preset {
  Reflections reflections;
  Combs combs;
  std::array<AllPassStage, 2> allPass{AllPassStage{.delay = address(0x00B1),
                                                   .gain = volume(0x5280),
                                                   .leftTarget = address(0x0264),
                                                   .rightTarget = address(0x01B2)},
                                      AllPassStage{.delay = address(0x007F),
                                                   .gain = volume(0x4EC0),
                                                   .leftTarget = address(0x0100),
                                                   .rightTarget = address(0x0080)}};
  float vLIn = volume(0x8000);
  float vRIn = volume(0x8000);
};
constexpr Preset Studio{};

// The depth the original sets on both sides (sound.c: initializeMusic): the reverb's output volume.
constexpr float Depth = volume(0x7000);

// Mixer frames per chip tick.
constexpr double TickFrames =
    static_cast<double>(MixSampleRate) / static_cast<double>(ChipReverb::SampleRate);

// The low-pass in front of the chip's rate cuts a little under its Nyquist frequency.
constexpr double LowPassHertz = 10000.0;

struct LowPassCoefficients {
  float b0 = 0.0F;
  float b1 = 0.0F;
  float b2 = 0.0F;
  float a1 = 0.0F;
  float a2 = 0.0F;
};

// A two-pole Butterworth low-pass by the bilinear transform.
LowPassCoefficients lowPassCoefficients() {
  const double k = std::tan(std::numbers::pi * LowPassHertz / static_cast<double>(MixSampleRate));
  const double q = std::numbers::sqrt2 / 2.0;
  const double norm = 1.0 / (1.0 + (k / q) + (k * k));
  const double b0 = k * k * norm;
  return {.b0 = static_cast<float>(b0),
          .b1 = static_cast<float>(2.0 * b0),
          .b2 = static_cast<float>(b0),
          .a1 = static_cast<float>(2.0 * ((k * k) - 1.0) * norm),
          .a2 = static_cast<float>((1.0 - (k / q) + (k * k)) * norm)};
}

const LowPassCoefficients& coefficients() {
  static const LowPassCoefficients value = lowPassCoefficients();
  return value;
}

// What the chip stores: saturated and rounded to 16 bits. The rounding also lets a fading tail
// reach silence or a cycle of the last bits, as on the chip, instead of lingering in denormal
// floats.
float toSample(float value) {
  return std::nearbyint(std::clamp(value, -1.0F, 32767.0F / 32768.0F) * 32768.0F) / 32768.0F;
}

} // namespace

ChipReverb::ChipReverb() noexcept {
  // The coefficients are computed once, off the audio thread's first pass.
  static_cast<void>(coefficients());
}

void ChipReverb::clear() noexcept {
  buffer_.fill(0.0F);
  position_ = 0;
  lowPass_.fill({});
  lastInput_.fill(0.0F);
  untilTick_ = 0.0;
  previousOutput_.fill(0.0F);
  output_.fill(0.0F);
}

void ChipReverb::process(std::span<const float> send, std::span<float> frames) noexcept {
  const LowPassCoefficients& c = coefficients();
  const std::size_t frameCount = std::min(send.size(), frames.size()) / OutputChannels;
  for (std::size_t frame = 0; frame < frameCount; ++frame) {
    std::array<float, OutputChannels> input{};
    for (std::size_t channel = 0; channel < OutputChannels; ++channel) {
      LowPass& filter = lowPass_[channel];
      const float x = send[(frame * OutputChannels) + channel];
      const float y = (c.b0 * x) + (c.b1 * filter.x1) + (c.b2 * filter.x2) - (c.a1 * filter.y1) -
                      (c.a2 * filter.y2);
      filter = {.x1 = x, .x2 = filter.x1, .y1 = y, .y2 = filter.y1};
      input[channel] = y;
    }
    // The chip ticks that fall between the last frame and this one, each on the input at its time.
    while (untilTick_ <= 1.0) {
      const auto at = static_cast<float>(untilTick_);
      tick(lastInput_[0] + ((input[0] - lastInput_[0]) * at),
           lastInput_[1] + ((input[1] - lastInput_[1]) * at));
      untilTick_ += TickFrames;
    }
    untilTick_ -= 1.0;
    lastInput_ = input;
    // This frame's place between the last two ticks.
    const auto between = static_cast<float>(1.0 - (untilTick_ / TickFrames));
    for (std::size_t channel = 0; channel < OutputChannels; ++channel) {
      const float from = previousOutput_[channel];
      frames[(frame * OutputChannels) + channel] += from + ((output_[channel] - from) * between);
    }
  }
}

// One step of the chip's formula: the reflections into the buffer, the four combs, the two
// all-pass filters and the output volume; then the buffer moves on by one sample.
void ChipReverb::tick(float left, float right) noexcept {
  const Preset& p = Studio;
  const float leftIn = p.vLIn * left;
  const float rightIn = p.vRIn * right;

  const auto reflect = [&](std::int32_t target, float in, std::int32_t source) {
    const float before = read(target - 1);
    write(target,
          ((in + (read(source) * p.reflections.vWall) - before) * p.reflections.vIir) + before);
  };
  const auto reflectPair = [&](const Reflection& pair) {
    reflect(pair.leftTarget, leftIn, pair.leftSource);
    reflect(pair.rightTarget, rightIn, pair.rightSource);
  };
  // The same side, then the other side.
  reflectPair(p.reflections.same);
  reflectPair(p.reflections.diff);

  const auto comb = [&](const std::array<std::int32_t, 4>& addresses) {
    float sum = 0.0F;
    for (std::size_t i = 0; i < addresses.size(); ++i) {
      sum += p.combs.gain[i] * read(addresses[i]);
    }
    return sum;
  };
  float leftOut = comb(p.combs.left);
  float rightOut = comb(p.combs.right);

  const auto allPass = [&](float value, std::int32_t target, const AllPassStage& stage) {
    const float delayed = read(target - stage.delay);
    const float stored = toSample(value - (stage.gain * delayed));
    write(target, stored);
    return toSample((stored * stage.gain) + delayed);
  };
  for (const AllPassStage& stage : p.allPass) {
    leftOut = allPass(leftOut, stage.leftTarget, stage);
    rightOut = allPass(rightOut, stage.rightTarget, stage);
  }

  previousOutput_ = output_;
  output_ = {leftOut * Depth, rightOut * Depth};
  position_ = (position_ + 1) % BufferSamples;
}

float ChipReverb::read(std::int32_t offset) const noexcept {
  const auto size = static_cast<std::int64_t>(BufferSamples);
  const std::int64_t index = ((static_cast<std::int64_t>(position_) + offset) % size + size) % size;
  return buffer_[static_cast<std::size_t>(index)];
}

void ChipReverb::write(std::int32_t offset, float value) noexcept {
  const auto size = static_cast<std::int64_t>(BufferSamples);
  const std::int64_t index = ((static_cast<std::int64_t>(position_) + offset) % size + size) % size;
  buffer_[static_cast<std::size_t>(index)] = toSample(value);
}

} // namespace dwe::audio
