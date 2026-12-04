#pragma once

#include <AudioOutput.hpp>

#include <atomic>
#include <cstdint>
#include <memory>
#include <utility>

#include "mixer.hpp"
#include "orders.hpp"
#include "orders/OrderSender.hpp"

namespace dwe::audio {

// What the two threads share, on the heap so the output's pointer to the mixer survives a move.
struct AudioShared {
  explicit AudioShared(std::unique_ptr<Output> device) : output{std::move(device)} {
    output->start(mixer);
  }

  OrderQueue queue;
  OrderSender orders{queue};
  EndQueue ends;
  VoicePositions positions{};
  std::atomic<std::uint64_t> musicTaken{0};
  Mixer mixer{queue, ends, positions, musicTaken};
  // Declared last, so it stops pulling from the mixer before the mixer goes.
  std::unique_ptr<Output> output;
};

} // namespace dwe::audio
