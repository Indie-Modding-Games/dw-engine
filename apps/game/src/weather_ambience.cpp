#include "weather_ambience.hpp"

#include <AssetId.hpp>
#include <AssetsSound.hpp>
#include <CoreLog.hpp>
#include <WeatherKinds.hpp>
#include <WeatherParticles.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <string_view>

namespace dwe::app {

namespace {

// The game pack's own sounds (sound/weather, synthesized, CC0), which a pack may replace, and
// the stand-ins of the base game's banks when they are missing: a steady high hiss of the factory
// maps' bank, a rising and fading gust of the frozen area's bank and a long low rumble of the
// ancient area's bank (sound/esall/<map sound id>).
constexpr std::array<std::string_view, 2> RainSounds{"sound/weather/rain",
                                                     "sound/esall/008/sample_004"};
constexpr std::array<std::string_view, 2> GustSounds{"sound/weather/wind",
                                                     "sound/esall/011/sample_004"};
constexpr std::array<std::string_view, 2> ThunderSounds{"sound/weather/thunder",
                                                        "sound/esall/005/sample_006"};
// The stand-in thunder is slowed down a little; the pack's own plays nearer its pitch.
constexpr float StandInThunderPitch = 0.62F;
constexpr float OwnThunderPitch = 0.85F;
// The rain loop's crossfade, in seconds: its end fades into its start.
constexpr double CrossfadeSeconds = 0.25;
constexpr float RainLoudest = 0.5F;
constexpr float GustLoudest = 0.45F;
constexpr float ThunderLoudest = 0.8F;
// A jump of the weather's seconds longer than this (a new map, a load) sounds no old thunder.
constexpr double LongestThunderGap = 1.0;

std::shared_ptr<audio::Clip> loadClip(const assets::VirtualFileSystem& files, std::string_view id) {
  auto parsed = assets::AssetId::parse(id);
  if (!parsed) {
    return nullptr;
  }
  const assets::AssetSource* source = files.resolve(*parsed);
  if (source == nullptr) {
    core::logDebug("weather: no sound {}: the ambience stays silent", id);
    return nullptr;
  }
  auto bytes = files.read(*parsed);
  if (!bytes) {
    return nullptr;
  }
  auto sound =
      source->file.extension() == ".wav" ? assets::decodeWav(*bytes) : assets::decodeOpus(*bytes);
  if (!sound || sound->channels == 0 || sound->pcm.empty()) {
    core::logWarning("weather: sound {} does not decode", id);
    return nullptr;
  }
  return std::make_shared<audio::Clip>(audio::Clip{.sampleRate = sound->sampleRate,
                                                   .channels = sound->channels,
                                                   .pcm = std::move(sound->pcm),
                                                   .loop = std::nullopt});
}

// The first of the sounds the packs have.
std::shared_ptr<audio::Clip> loadFirst(const assets::VirtualFileSystem& files,
                                       std::span<const std::string_view> ids, bool* first) {
  for (const std::string_view id : ids) {
    if (auto clip = loadClip(files, id)) {
      if (first != nullptr) {
        *first = id == ids.front();
      }
      return clip;
    }
  }
  return nullptr;
}

// Makes a clip loop whole without a click: its last frames are faded into its first ones and cut.
void loopWithCrossfade(audio::Clip& clip) {
  const std::uint64_t frames = clip.frameCount();
  const auto fade = std::min<std::uint64_t>(
      static_cast<std::uint64_t>(CrossfadeSeconds * clip.sampleRate), frames / 3);
  if (fade == 0) {
    clip.loop = audio::ClipLoop{.start = 0, .length = frames};
    return;
  }
  const std::uint64_t kept = frames - fade;
  for (std::uint64_t frame = 0; frame < fade; ++frame) {
    const float in = static_cast<float>(frame) / static_cast<float>(fade);
    for (std::uint16_t channel = 0; channel < clip.channels; ++channel) {
      const std::size_t start = (frame * clip.channels) + channel;
      const std::size_t tail = ((kept + frame) * clip.channels) + channel;
      const float mixed = (static_cast<float>(clip.pcm[start]) * in) +
                          (static_cast<float>(clip.pcm[tail]) * (1.0F - in));
      clip.pcm[start] = static_cast<std::int16_t>(std::clamp(mixed, -32768.0F, 32767.0F));
    }
  }
  clip.pcm.resize(kept * clip.channels);
  clip.loop = audio::ClipLoop{.start = 0, .length = kept};
}

// Keeps a loop playing at `gain`: its volume ramps while it plays, it stops at 0 and starts again
// above.
template <class Loop>
void followLoop(audio::Audio& audio, Loop& loop, float gain) {
  if (!loop.clip || gain == loop.playing) {
    return;
  }
  loop.playing = gain;
  if (loop.voice && gain > 0.0F && audio.isActive(*loop.voice)) {
    audio.setGain(*loop.voice, gain);
    return;
  }
  if (loop.voice) {
    audio.stop(*loop.voice);
    loop.voice.reset();
  }
  if (gain > 0.0F) {
    if (auto voice = audio.play({.clip = loop.clip, .gain = gain})) {
      loop.voice = *voice;
    }
  }
}

template <class Loop>
void silence(audio::Audio* audio, Loop& loop) {
  if (audio != nullptr && loop.voice) {
    audio->stop(*loop.voice);
  }
  loop.voice.reset();
  loop.playing = 0.0F;
}

float unit(std::uint64_t value) {
  return static_cast<float>(game::weather::splitmix(value) >> 40U) / static_cast<float>(1U << 24U);
}

} // namespace

WeatherAmbience::WeatherAmbience(audio::Audio* audio, const assets::VirtualFileSystem& files)
    : audio_(audio), files_(&files) {}

WeatherAmbience::~WeatherAmbience() {
  stop();
}

float WeatherAmbience::rainGain(float rain) {
  return std::clamp(rain, 0.0F, 1.0F) * RainLoudest;
}

void WeatherAmbience::loadClips() {
  loaded_ = true;
  if (auto rain = loadFirst(*files_, RainSounds, nullptr)) {
    loopWithCrossfade(*rain);
    if (audio::checkClip(*rain)) {
      rain_.clip = std::move(rain);
    }
  }
  clips_.gust = loadFirst(*files_, GustSounds, nullptr);
  bool ownThunder = false;
  clips_.thunder = loadFirst(*files_, ThunderSounds, &ownThunder);
  clips_.thunderPitch = ownThunder ? OwnThunderPitch : StandInThunderPitch;
}

void WeatherAmbience::update(const game::weather::WeatherLook& look, double seconds,
                             double weatherSeconds) {
  if (audio_ == nullptr) {
    return;
  }
  if (!loaded_ && (look.rain > 0.0F || look.snow > 0.0F || look.wind > 0.0F)) {
    loadClips();
  }
  // Thunder: each strike whose thunder time passed since the last frame.
  const std::optional<double> from = heardUntil_;
  heardUntil_ = weatherSeconds;
  if (clips_.thunder && look.storm > 0.0F && from && weatherSeconds > *from &&
      weatherSeconds - *from < LongestThunderGap) {
    const auto first =
        static_cast<std::int64_t>(std::floor((*from - LongestThunderDelay) / LightningSlotSeconds));
    const auto last = static_cast<std::int64_t>(std::floor(weatherSeconds / LightningSlotSeconds));
    for (std::int64_t slot = first; slot <= last; ++slot) {
      const std::optional<LightningStrike> strike = lightningStrike(slot);
      if (!strike || strike->thunder <= *from || strike->thunder > weatherSeconds) {
        continue;
      }
      // Far strikes are lower and quieter.
      const auto key = static_cast<std::uint64_t>(slot);
      static_cast<void>(audio_->play({.clip = clips_.thunder,
                                      .gain = ThunderLoudest * look.storm * strike->strength,
                                      .pitch = clips_.thunderPitch + (0.25F * strike->strength) +
                                               (0.08F * unit((key * 5) + 1))}));
    }
  }
  followLoop(*audio_, rain_, rainGain(look.rain));
  // Gusts with the snow and the wind, closer together in a strong wind.
  const float blowing = std::max(look.snow, look.wind);
  if (!clips_.gust || blowing <= 0.0F) {
    return;
  }
  gustSeconds_ -= seconds;
  if (gustSeconds_ > 0.0) {
    return;
  }
  ++gusts_;
  // Every 3 to 8 seconds (down to about half in full wind), at its own volume and pitch.
  gustSeconds_ = (3.0 + (5.0 * unit(gusts_ * 3))) *
                 (1.0 - (0.55 * static_cast<double>(std::clamp(look.wind, 0.0F, 1.0F))));
  const float gustGain = GustLoudest * blowing * (0.5F + (0.5F * unit((gusts_ * 3) + 1)));
  const float pitch = 0.8F + (0.35F * unit((gusts_ * 3) + 2));
  static_cast<void>(audio_->play({.clip = clips_.gust, .gain = gustGain, .pitch = pitch}));
}

void WeatherAmbience::followCustom(const game::weather::CustomWeatherKind* kind, float strength) {
  if (audio_ == nullptr) {
    return;
  }
  const std::string sound = kind != nullptr ? kind->sound.value_or("") : "";
  if (sound != custom_.sound) {
    silence(audio_, custom_);
    custom_.sound = sound;
    custom_.clip.reset();
    if (auto clip = sound.empty() ? nullptr : loadClip(*files_, sound)) {
      loopWithCrossfade(*clip);
      if (audio::checkClip(*clip)) {
        custom_.clip = std::move(clip);
      }
    }
  }
  followLoop(*audio_, custom_, std::clamp(strength, 0.0F, 1.0F) * RainLoudest);
}

void WeatherAmbience::stop() {
  silence(audio_, rain_);
  silence(audio_, custom_);
}

} // namespace dwe::app
