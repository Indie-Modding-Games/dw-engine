#include <Audio.hpp>
#include <AudioMixing.hpp>
#include <AudioOutput.hpp>
#include <SoundFont.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numeric>
#include <span>
#include <utility>
#include <vector>

#include "MixerRig.hpp"
#include "clip_fixtures.hpp"
#include "media_fixtures.hpp"
#include "voices/ChipInterpolation.hpp"

using namespace dwe::audio;
using namespace dwe::audio::tests;
using dwe::assets::testing::ByteWriter;

namespace {

constexpr float SampleLevel = 0.5F;
constexpr int SampleFrames = 256;

// A font with one looping sample that holds one level, in a zone with this attenuation (centibels)
// and pan (thousandths).
std::vector<std::byte> steadyFont(std::int16_t attenuation, std::int16_t pan) {
  const auto word = [](int value) { return static_cast<std::uint16_t>(value); };
  ByteWriter pcm;
  for (int i = 0; i < SampleFrames; ++i) {
    pcm.u16(word(16384));
  }
  pcm.zeros(92);
  ByteWriter zone;
  for (const auto& [generator, value] :
       {std::pair{48, int{attenuation}}, std::pair{17, int{pan}}, std::pair{58, 60},
        std::pair{54, 1}, std::pair{53, 0}, std::pair{0, 0}}) {
    zone.u16(word(generator)).u16(word(value));
  }
  ByteWriter tables;
  tables.chunk("phdr", ByteWriter{}.zeros(38).zeros(24).u16(1).zeros(12).data());
  tables.chunk("pbag", ByteWriter{}.zeros(4).u16(1).u16(0).data());
  tables.chunk("pmod", ByteWriter{}.zeros(10).data());
  tables.chunk("pgen", ByteWriter{}.u16(41).u16(0).zeros(4).data());
  tables.chunk("inst", ByteWriter{}.zeros(22).zeros(20).u16(1).data());
  tables.chunk("ibag", ByteWriter{}.zeros(4).u16(5).u16(0).data());
  tables.chunk("imod", ByteWriter{}.zeros(10).data());
  tables.chunk("igen", zone.data());
  tables.chunk("shdr", ByteWriter{}
                           .zeros(20)
                           .u32(0)
                           .u32(SampleFrames)
                           .u32(64)
                           .u32(192)
                           .u32(MixSampleRate)
                           .u16(60)
                           .u16(0)
                           .u16(1)
                           .zeros(46)
                           .data());
  return dwe::assets::testing::soundFontOf(pcm.data(), tables.data());
}

struct Note {
  std::uint8_t velocity = 127;
  std::uint8_t volume = 127;
  std::uint8_t pan = 64;
  std::int16_t attenuation = 0;
  std::int16_t zonePan = 0;
};

struct Sides {
  float left = 0.0F;
  float right = 0.0F;
};

// What a held note settles at.
Sides heldLevel(const Note& note) {
  using Kind = dwe::assets::SongEvent::Kind;
  const auto font = SoundFont::load(steadyFont(note.attenuation, note.zonePan));
  REQUIRE(font);
  dwe::assets::Song song;
  song.division = 96;
  song.events = {{.tick = 0, .kind = Kind::Control, .key = 7, .value = note.volume},
                 {.tick = 0, .kind = Kind::Control, .key = 10, .value = note.pan},
                 {.tick = 0, .kind = Kind::NoteOn, .key = 60, .value = note.velocity}};
  song.endTick = 9600;
  MixerRig rig;
  rig.send(MusicOrder{.serial = 1, .synth = (*font)->synth(), .song = &song, .loops = false});
  constexpr std::size_t Frames = 9600;
  const auto out = rig.render(Frames);
  rig.send(MusicStopOrder{.serial = 2});
  rig.render(1);
  return {.left = out[(Frames - 1) * 2], .right = out[((Frames - 1) * 2) + 1]};
}

} // namespace

TEST_CASE("a song's velocity, channel and zone volumes are squared, as the sound library does") {
  CHECK(heldLevel({}).left == doctest::Approx(SampleLevel).epsilon(0.01));
  CHECK(heldLevel({}).right == doctest::Approx(SampleLevel).epsilon(0.01));
  const float half = 64.0F / 127.0F;
  CHECK(heldLevel({.velocity = 64}).left ==
        doctest::Approx(SampleLevel * half * half).epsilon(0.01));
  CHECK(heldLevel({.volume = 64}).left == doctest::Approx(SampleLevel * half * half).epsilon(0.01));
  // 6 dB in the zone, squared to 12.
  CHECK(heldLevel({.attenuation = 60}).left ==
        doctest::Approx(SampleLevel * std::pow(10.0F, -0.6F)).epsilon(0.01));
}

TEST_CASE("a song's pan lowers only the far side") {
  const float far = SampleLevel * std::pow((127.0F - 96.0F) / 63.0F, 2.0F);
  for (const Note& note : {Note{.pan = 96}, Note{.zonePan = 250}}) {
    const Sides sides = heldLevel(note);
    CHECK(sides.left == doctest::Approx(far).epsilon(0.02));
    CHECK(sides.right == doctest::Approx(SampleLevel).epsilon(0.01));
  }
}

TEST_CASE("the chip's filter weighs four samples and keeps the level") {
  for (const float fraction : {0.0F, 0.25F, 0.5F, 0.75F}) {
    const ChipWeights weights = chipWeights(fraction);
    CHECK(std::reduce(weights.begin(), weights.end()) == doctest::Approx(1.0F));
  }
  // On a sample its neighbours still count: the chip gives them about a seventh each.
  CHECK(chipWeights(0.0F)[1] == doctest::Approx(0.70F).epsilon(0.01));
  CHECK(chipWeights(0.0F)[0] == doctest::Approx(chipWeights(0.0F)[2]));
  CHECK(chipInterpolate(1.0F, 1.0F, 1.0F, 1.0F, 0.99999999F) == doctest::Approx(1.0F));
}

TEST_CASE("a song that steps back leaves its bus's clips alone and waits where it was") {
  using Event = dwe::assets::SongEvent;
  const auto font = SoundFont::load(steadyFont(0, 0));
  REQUIRE(font);
  dwe::assets::Song song;
  song.division = 96;
  song.endTick = 96;
  song.events = {{.tick = 0, .kind = Event::Kind::NoteOn, .key = 60, .value = 127},
                 {.tick = 96, .kind = Event::Kind::NoteOff, .key = 60}};
  const auto loudest = [](const std::vector<float>& out) {
    return std::abs(std::ranges::max(out, {}, [](float sample) { return std::abs(sample); }));
  };
  constexpr std::size_t RampFrames = 480;
  auto rig = std::make_unique<MixerRig>();
  rig->send(ReverbOrder{.enabled = false});
  rig->send(MusicOrder{.serial = 1, .synth = (*font)->synth(), .song = &song, .loops = false});
  CHECK(loudest(rig->render(2048)) > 0.0F);

  rig->send(VolumeOrder{.control = VolumeControl::Song, .volume = 0.0F});
  rig->render(RampFrames);
  CHECK(loudest(rig->render(MixSampleRate * 2)) == 0.0F);
  const auto clip = steadyClip(16384, 4, ClipLoop{.start = 0, .length = 4});
  rig->play({.slot = 0, .generation = 1}, *clip, Bus::Music);
  CHECK(loudest(rig->render(4)) == doctest::Approx(SampleLevel * std::sqrt(0.5F)));
  rig->send(StopOrder{.voice = {.slot = 0, .generation = 1}});
  rig->render(MixSampleRate / 10);

  // The note lasts half a second, and more than two have gone by.
  rig->send(VolumeOrder{.control = VolumeControl::Song, .volume = 1.0F});
  rig->render(RampFrames);
  CHECK(loudest(rig->render(2048)) > 0.0F);
  rig->send(MusicStopOrder{.serial = 2});
  rig->render(1);
}
