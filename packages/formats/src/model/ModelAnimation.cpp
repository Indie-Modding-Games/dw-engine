#include <ByteReader.hpp>
#include <ModelAnimation.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "AnimationMomentum.hpp"

namespace dwe::formats::model {

namespace {

using animation::BoneMotion;
using animation::ChannelCount;
using animation::FirstRotationChannel;
using animation::Fixed12;

constexpr std::uint16_t HasScaleBit = 0x8000;
constexpr std::uint16_t FrameMask = 0x0FFF;
constexpr std::uint16_t OpcodeShift = 12;
constexpr std::uint16_t LoopStartBit = 0x1000;
constexpr std::uint16_t KeyframeEntryBit = 0x8000;
constexpr std::uint16_t EntryBoneMask = 0x3F;
constexpr std::uint16_t FirstChannelBit = 0x4000;
constexpr std::uint16_t LoopCountMask = 0xFF;
// Guards one tick against a stream that keeps jumping back without advancing time.
constexpr std::uint32_t MaxInstructionsPerTick = 0x10000;

enum class Opcode : std::uint8_t {
  Keyframe = 0,
  LoopStart = 1,
  LoopEnd = 2,
  TextureMove = 3,
  Sound = 4
};

// Reads the 16-bit words of an animation's stream.
class StreamCursor {
public:
  StreamCursor(std::span<const std::byte> stream, std::uint8_t id) : stream_(stream), id_(id) {}

  [[nodiscard]] core::Result<std::uint16_t> word(std::size_t at) const {
    const auto value = stream_.u16(at);
    if (!value) {
      return core::fail(
          std::format("animation {} reads past the end of its stream at {:#x}", id_, at));
    }
    return *value;
  }
  [[nodiscard]] core::Result<std::uint16_t> peek() const { return word(at_); }
  core::Result<std::uint16_t> next() {
    auto value = word(at_);
    at_ += 2;
    return value;
  }
  [[nodiscard]] std::size_t at() const { return at_; }
  void skip() { at_ += 2; }
  void seek(std::size_t at) { at_ = at; }

private:
  ByteReader stream_;
  std::uint8_t id_ = 0;
  std::size_t at_ = 0;
};

// The loops of the stream: the one running and those already seen, for Animation::loops.
struct LoopTracker {
  std::uint8_t count = 0;
  std::uint8_t startCount = 0;
  std::optional<std::size_t> start;
  std::vector<std::size_t> ends;
  std::array<std::optional<std::uint32_t>, std::numeric_limits<std::uint16_t>::max() + 1>
      firstTickOfFrame{};

  void begin(std::uint8_t loopCount, std::size_t at) {
    count = loopCount;
    start = at;
    startCount = loopCount;
  }

  void noteFrame(std::int16_t frame, std::uint32_t tick) {
    auto& first = firstTickOfFrame[static_cast<std::uint16_t>(frame)];
    if (!first) {
      first = tick;
    }
  }

  // The loop that ends at endAt, the first time it is seen.
  std::optional<AnimationLoop> noteEnd(std::size_t endAt, std::int16_t target, std::uint32_t tick) {
    if (std::ranges::contains(ends, endAt)) {
      return std::nullopt;
    }
    ends.push_back(endAt);
    // The tick after the one that ran the target frame's instructions is the one the jump repeats.
    const auto& first = firstTickOfFrame[static_cast<std::uint16_t>(target)];
    const std::uint32_t firstTick = first && *first < tick ? *first + 1 : tick;
    return AnimationLoop{.firstTick = firstTick, .lastTick = tick, .count = startCount};
  }
};

class Simulator {
public:
  Simulator(std::span<const std::byte> stream, std::uint8_t id, std::size_t boneCount)
      : cursor_(stream, id), motion_(boneCount, id) {
    animation_.id = id;
    animation_.boneCount = boneCount;
  }

  core::Result<Animation> run() {
    if (auto started = start(); !started) {
      return std::unexpected(started.error());
    }
    while (true) {
      if (tick_ >= MaxAnimationTicks) {
        return core::fail(std::format("animation {} does not end within {} ticks", animation_.id,
                                      MaxAnimationTicks));
      }
      motion_.applyMomentum();
      animation_.poses.insert(animation_.poses.end(), motion_.poses().begin(),
                              motion_.poses().end());
      animation_.rootMotion.push_back(motion_.rootMotion());
      loops_.noteFrame(frame_, tick_);

      auto running = runInstructions();
      if (!running) {
        return std::unexpected(running.error());
      }
      if (!*running || frame_ == static_cast<std::int16_t>(animation_.frameCount)) {
        break;
      }
      frame_ = static_cast<std::int16_t>(frame_ + 1);
      ++tick_;
    }
    return std::move(animation_);
  }

private:
  // startAnimation: the header, then the initial pose of every bone but the root.
  core::Result<void> start() {
    const auto header = cursor_.next();
    if (!header) {
      return std::unexpected(header.error());
    }
    animation_.hasScale = (*header & HasScaleBit) != 0;
    animation_.frameCount = *header & static_cast<std::uint16_t>(~HasScaleBit);
    motion_.pose(0) = {.scale = {Fixed12, Fixed12, Fixed12}, .rotation = {}, .location = {}};
    for (std::size_t bone = 1; bone < motion_.boneCount(); ++bone) {
      if (auto read = readInitialPose(bone); !read) {
        return read;
      }
    }
    return {};
  }

  core::Result<void> readInitialPose(std::size_t bone) {
    std::array<std::int16_t, ChannelCount> values{Fixed12, Fixed12, Fixed12};
    for (std::size_t channel = animation_.hasScale ? 0 : FirstRotationChannel;
         channel < ChannelCount; ++channel) {
      const auto value = cursor_.next();
      if (!value) {
        return std::unexpected(value.error());
      }
      values[channel] = static_cast<std::int16_t>(*value);
    }
    motion_.pose(bone) = {.scale = {values[0], values[1], values[2]},
                          .rotation = {values[3], values[4], values[5]},
                          .location = {values[6], values[7], values[8]}};
    return {};
  }

  // The original tests a single bit here, so any opcode with bit 12 set would be taken as a loop
  // start. The streams of the original never have one at this point.
  core::Result<void> enterLoopStart() {
    const auto current = cursor_.peek();
    if (!current) {
      return std::unexpected(current.error());
    }
    if ((*current & LoopStartBit) == 0) {
      return {};
    }
    cursor_.skip();
    loops_.begin(static_cast<std::uint8_t>(*current & LoopCountMask), cursor_.at());
    return readLoopEndFrame();
  }

  core::Result<void> readLoopEndFrame() {
    const auto following = cursor_.peek();
    if (!following) {
      return std::unexpected(following.error());
    }
    loopEndFrame_ = static_cast<std::int16_t>(*following & FrameMask);
    return {};
  }

  // The body of tickAnimation after the momentum. Returns false when a loop repeats forever.
  core::Result<bool> runInstructions() {
    if (auto entered = enterLoopStart(); !entered) {
      return std::unexpected(entered.error());
    }
    std::uint32_t executed = 0;
    while (frame_ == loopEndFrame_) {
      if (++executed > MaxInstructionsPerTick) {
        return core::fail(std::format("animation {} runs more than {} instructions in one tick",
                                      animation_.id, MaxInstructionsPerTick));
      }
      auto running = execute();
      if (!running || !*running) {
        return running;
      }
      if (auto read = readLoopEndFrame(); !read) {
        return std::unexpected(read.error());
      }
    }
    return true;
  }

  // Runs one instruction. Returns false when a loop repeats forever.
  core::Result<bool> execute() {
    const auto instruction = cursor_.next();
    if (!instruction) {
      return std::unexpected(instruction.error());
    }
    const auto opcode = static_cast<std::uint8_t>(*instruction >> OpcodeShift);
    core::Result<void> done;
    switch (static_cast<Opcode>(opcode)) {
    case Opcode::Keyframe:
      done = readKeyframe();
      break;
    case Opcode::LoopStart:
      loops_.begin(static_cast<std::uint8_t>(*instruction & LoopCountMask), cursor_.at());
      break;
    case Opcode::LoopEnd:
      return endLoop();
    case Opcode::TextureMove:
      done = readTextureMove();
      break;
    case Opcode::Sound:
      done = readSound();
      break;
    default:
      // The original's switch has no case for it and would execute the same word forever.
      return core::fail(std::format("animation {} has unknown opcode {} at {:#x}", animation_.id,
                                    opcode, cursor_.at() - 2));
    }
    if (!done) {
      return std::unexpected(done.error());
    }
    return true;
  }

  // animHandleKeyFrameInstruction: entries while the next word has bit 15, each a bone, a divisor
  // and one value per channel flagged in bits 14 (channel 0) to 6 (channel 8).
  core::Result<void> readKeyframe() {
    while (true) {
      const auto entry = cursor_.peek();
      if (!entry) {
        return std::unexpected(entry.error());
      }
      if ((*entry & KeyframeEntryBit) == 0) {
        return {};
      }
      cursor_.skip();
      if (auto read = readKeyframeEntry(*entry); !read) {
        return read;
      }
    }
  }

  core::Result<void> readKeyframeEntry(std::uint16_t entry) {
    const std::size_t bone = entry & EntryBoneMask;
    if (bone >= motion_.boneCount()) {
      return core::fail(std::format("animation {} moves bone {} of {}", animation_.id, bone,
                                    motion_.boneCount()));
    }
    const auto divisor = cursor_.next();
    if (!divisor) {
      return std::unexpected(divisor.error());
    }
    std::uint16_t flag = FirstChannelBit;
    for (std::size_t channel = 0; channel < ChannelCount; ++channel, flag >>= 1U) {
      if ((entry & flag) == 0) {
        continue;
      }
      const auto value = cursor_.next();
      if (!value) {
        return std::unexpected(value.error());
      }
      if (*divisor == 0) {
        return core::fail(
            std::format("animation {} divides by zero at {:#x}", animation_.id, cursor_.at()));
      }
      motion_.channel(bone, channel)
          .set(static_cast<std::int16_t>(*value), static_cast<std::int16_t>(*divisor));
    }
    return {};
  }

  // Loop end: count down, then fall through or jump back to the word after the loop start. Returns
  // false when the loop repeats forever.
  core::Result<bool> endLoop() {
    if (!loops_.start) {
      return core::fail(std::format("animation {} ends a loop at {:#x} that never started",
                                    animation_.id, cursor_.at() - 2));
    }
    const std::size_t loopStart = *loops_.start;
    if (loops_.count != LoopForever) {
      --loops_.count;
    }
    if (loops_.count == 0) {
      cursor_.skip();
      return true;
    }
    const auto target = cursor_.next();
    if (!target) {
      return std::unexpected(target.error());
    }
    const auto frame = static_cast<std::int16_t>(*target);
    if (auto loop = loops_.noteEnd(cursor_.at() - 4, frame, tick_)) {
      animation_.loops.push_back(*loop);
    }
    if (loops_.count == LoopForever) {
      // A count that started at 0 wraps to 0xFF here, and from then on the original loops forever
      // too.
      animation_.endsInLoop = true;
      return false;
    }
    frame_ = frame;
    cursor_.seek(loopStart);
    return true;
  }

  core::Result<void> readTextureMove() {
    std::array<std::uint16_t, 3> values{};
    for (auto& value : values) {
      const auto read = cursor_.next();
      if (!read) {
        return std::unexpected(read.error());
      }
      value = *read;
    }
    const auto high = [](std::uint16_t value) { return static_cast<std::uint8_t>(value >> 8U); };
    const auto low = [](std::uint16_t value) { return static_cast<std::uint8_t>(value & 0xFFU); };
    animation_.textureMoves.push_back({.tick = tick_,
                                       .srcX = high(values[0]),
                                       .srcY = low(values[0]),
                                       .width = high(values[1]),
                                       .height = low(values[1]),
                                       .dstX = high(values[2]),
                                       .dstY = low(values[2])});
    return {};
  }

  core::Result<void> readSound() {
    const auto value = cursor_.next();
    if (!value) {
      return std::unexpected(value.error());
    }
    animation_.sounds.push_back({.tick = tick_,
                                 .bank = static_cast<std::uint8_t>(*value >> 8U),
                                 .sound = static_cast<std::uint8_t>(*value & 0xFFU)});
    return {};
  }

  StreamCursor cursor_;
  BoneMotion motion_;
  LoopTracker loops_;
  Animation animation_;
  std::uint32_t tick_ = 0;
  std::int16_t frame_ = 1;
  std::int16_t loopEndFrame_ = 1;
};

} // namespace

core::Result<Animation> simulateAnimation(std::span<const std::byte> stream, std::uint8_t id,
                                          std::size_t boneCount) {
  if (boneCount == 0 || boneCount > MaxAnimationBones) {
    return core::fail(
        std::format("animation {}: a skeleton of {} bones is not supported", id, boneCount));
  }
  Simulator simulator(stream, id, boneCount);
  return simulator.run();
}

} // namespace dwe::formats::model
