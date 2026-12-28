// The one translation unit that compiles the music synthesizer, a single-header library
// (docs/architecture/audio.md, "Music (stretch 3)").
#include <algorithm>
#include <cmath>
#include <cstddef>

#include "synth_render.hpp"
#include "voices/ChipInterpolation.hpp"

#define TSF_INTERPOLATE(input, pos, next, alpha, region, looping, loopStart, loopEnd)              \
  dwe::audio::chipInterpolate(                                                                     \
      (input)[(pos) > (region)->offset ? (pos) - 1 : (pos)], (input)[pos], (input)[next],          \
      (input)[(looping) && (next) >= (loopEnd) ? (loopStart)                                       \
                                               : std::min((next) + 1, (region)->end)],             \
      alpha)
#define TSF_IMPLEMENTATION
#include <tsf.h>

namespace dwe::audio {

namespace {

// The SoundFont's full reverb send, in 0.1 %.
constexpr int FullReverbSend = 1000;
// The synthesizer reads a zone's attenuation at a tenth of its size (tsf.h: GEN_FLOAT_LIMITATTN).
constexpr float AttenuationScale = 10.0F;
constexpr float LevelPower = 2.0F;
constexpr float PanSteps = 128.0F;
constexpr float PanCentre = 64.0F;
constexpr float PanMax = 127.0F;
constexpr float PanSide = PanMax - PanCentre;

struct Sides {
  float left = 1.0F;
  float right = 1.0F;
};

// The sound library's pan: the side it leans to keeps its level and the other one falls.
Sides songPan(float pan) {
  const float value = PanCentre + (pan * PanSteps);
  const float side = value < PanCentre ? value : PanMax - value;
  const float level = std::pow(std::clamp(side / PanSide, 0.0F, 1.0F), LevelPower);
  return value < PanCentre ? Sides{.left = 1.0F, .right = level}
                           : Sides{.left = level, .right = 1.0F};
}

void panVoice(const tsf& synth, tsf_voice& voice) {
  const Sides zone = songPan(voice.region->pan);
  const Sides channel = songPan(synth.channels->channels[voice.playingChannel].panOffset);
  voice.panFactorLeft = zone.left * channel.left;
  voice.panFactorRight = zone.right * channel.right;
}

void setupSongVoice(tsf* synth, tsf_voice* voice) {
  const float velocity = voice->noteGainDB + voice->region->attenuation;
  const float attenuation = voice->region->attenuation * AttenuationScale;
  tsf_channel_setup_voice(synth, voice);
  voice->noteGainDB = (LevelPower * (velocity - attenuation)) +
                      synth->channels->channels[voice->playingChannel].gainDB;
}

} // namespace

void useSongLevels(tsf* synth) noexcept {
  synth->channels->setupVoice = &setupSongVoice;
}

// The synthesizer's own loop (tsf_render_float) with each voice rendered on its own, so the voices
// whose zone has a reverb send also reach the chip's reverb.
void renderSynth(tsf* synth, std::span<float> dry, std::span<float> wet,
                 std::span<float> scratch) noexcept {
  const auto frames = static_cast<int>(dry.size() / 2);
  std::ranges::fill(dry, 0.0F);
  std::ranges::fill(wet, 0.0F);
  tsf_voice* const end = synth->voices + synth->voiceNum;
  for (tsf_voice* voice = synth->voices; voice != end; ++voice) {
    if (voice->playingPreset == -1) {
      continue;
    }
    panVoice(*synth, *voice);
    const int send = std::clamp(voice->region->reverbEffectsSend, 0, FullReverbSend);
    if (send == 0) {
      tsf_voice_render(synth, voice, dry.data(), frames);
      continue;
    }
    const auto voiceFrames = scratch.first(dry.size());
    std::ranges::fill(voiceFrames, 0.0F);
    tsf_voice_render(synth, voice, voiceFrames.data(), frames);
    const float gain = static_cast<float>(send) / static_cast<float>(FullReverbSend);
    for (std::size_t i = 0; i < voiceFrames.size(); ++i) {
      dry[i] += voiceFrames[i];
      wet[i] += voiceFrames[i] * gain;
    }
  }
}

} // namespace dwe::audio
