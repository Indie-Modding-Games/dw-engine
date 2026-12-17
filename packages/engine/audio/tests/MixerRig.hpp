#pragma once

#include <AudioClip.hpp>
#include <AudioMixing.hpp>
#include <AudioVoice.hpp>

#include <doctest/doctest.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "mixer.hpp"
#include "orders.hpp"

namespace dwe::audio::tests {

// A mixer with its two queues, standing in for both threads.
struct MixerRig {
  OrderQueue orders;
  EndQueue ends;
  VoicePositions positions{};
  std::atomic<std::uint64_t> musicTaken{0};
  Mixer mixer{orders, ends, positions, musicTaken};

  void send(const Order& order) { REQUIRE(orders.push(order)); }

  void play(VoiceId voice, const Clip& clip, Bus bus = Bus::Effects, float pan = 0.0F,
            float pitch = 1.0F) {
    send(PlayOrder{
        .voice = voice, .clip = &clip, .bus = bus, .gain = 1.0F, .pan = pan, .pitch = pitch});
  }

  std::vector<float> render(std::size_t frames) {
    std::vector<float> samples(frames * OutputChannels);
    mixer.render(samples);
    return samples;
  }

  std::vector<VoiceId> ended() {
    std::vector<VoiceId> voices;
    while (const auto end = ends.pop()) {
      voices.push_back(end->voice);
    }
    return voices;
  }
};

} // namespace dwe::audio::tests
