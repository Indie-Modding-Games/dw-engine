#include "VabYaml.hpp"

#include <AudioSeq.hpp>
#include <AudioVab.hpp>
#include <AudioVhb.hpp>
#include <CoreYaml.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "YamlScalars.hpp"

namespace dwe::dwx::sound {

namespace {

namespace audio = formats::audio;
using core::YamlNode;
using yaml::number;
using yaml::numberPair;
using yaml::quoted;

constexpr int SemitoneSteps = 128; // the fine tune unit of a tone
constexpr std::uint8_t FirstPerTypeVabSlot =
    3; // playSound: vabs 3-7 play program 0 at the note of the value
constexpr std::uint8_t LastPerTypeVabSlot = 7;
constexpr int SoundValueBaseNote =
    60; // playSound: other vabs play program v / 16 at note 60 + v % 16
constexpr int SoundValueNotes = 16;

} // namespace

// The tone that plays each sample first, in program and tone order.
std::map<std::size_t, audio::ToneAttributes> firstToneOfEachSample(const audio::Vab& vab) {
  std::map<std::size_t, audio::ToneAttributes> tones;
  for (const auto& block : vab.toneBlocks) {
    for (const auto& tone : vab.tonesOf(block.program)) {
      tones.try_emplace(static_cast<std::size_t>(tone.vag), tone);
    }
  }
  return tones;
}

// The rate at which a tone plays its sample at its own top key: the chip's 44100 Hz moved by the
// key's distance to the centre, in 128ths of a semitone (packages/formats/audio: toneFineTune).
std::uint32_t playbackRate(const audio::ToneAttributes& tone) {
  const int steps = (tone.max * SemitoneSteps) - ((tone.center * SemitoneSteps) + tone.shift);
  return static_cast<std::uint32_t>(
      std::lround(ChipRate * std::exp2(steps / (12.0 * SemitoneSteps))));
}

YamlNode vabNode(const audio::Vab& vab) {
  YamlNode node = YamlNode::mapping();
  node.set("version", number(vab.header.version));
  node.set("id", number(vab.header.id));
  node.set("programs", number(vab.header.ps));
  node.set("tones", number(vab.header.ts));
  node.set("samples", number(vab.header.vs));
  node.set("master_volume", number(vab.header.mvol));
  node.set("pan", number(vab.header.pan));
  node.set("attr1", number(vab.header.attr1));
  node.set("attr2", number(vab.header.attr2));
  return node;
}

namespace {

YamlNode toneNode(std::size_t index, const audio::ToneAttributes& tone) {
  YamlNode node = YamlNode::mapping();
  node.set("tone", number(index));
  node.set("keys", numberPair(tone.min, tone.max));
  node.set("center", number(tone.center));
  node.set("shift", number(tone.shift));
  node.set("volume", number(tone.vol));
  node.set("pan", number(tone.pan));
  node.set("priority", number(tone.prior));
  node.set("mode", number(tone.mode));
  node.set("sample", number(tone.vag));
  node.set("pitch_bend", numberPair(tone.pbmin, tone.pbmax));
  node.set("vibrato", numberPair(tone.vibW, tone.vibT));
  node.set("portamento", numberPair(tone.porW, tone.porT));
  node.set("adsr", quoted(std::format("{:04x} {:04x}", tone.adsr1, tone.adsr2)));
  return node;
}

} // namespace

YamlNode programsNode(const audio::Vab& vab) {
  YamlNode programs = YamlNode::sequence();
  for (const auto& block : vab.toneBlocks) {
    const auto& attributes = vab.programs[block.program];
    YamlNode node = YamlNode::mapping();
    node.set("program", number(block.program));
    node.set("master_volume", number(attributes.mvol));
    node.set("pan", number(attributes.mpan));
    node.set("priority", number(attributes.prior));
    node.set("mode", number(attributes.mode));
    node.set("attr", number(attributes.attr));
    YamlNode tones = YamlNode::sequence();
    const auto programTones = vab.tonesOf(block.program);
    for (std::size_t i = 0; i < programTones.size(); ++i) {
      tones.append(toneNode(i, programTones[i]));
    }
    node.set("tones", std::move(tones));
    programs.append(std::move(node));
  }
  return programs;
}

// The VAB fields with values the SoundFont does not carry; the YAML keeps them all.
YamlNode notInSoundFontNode(const audio::Vab& vab) {
  std::vector<std::string_view> fields;
  const auto anyTone = [&vab](auto predicate) {
    return std::ranges::any_of(vab.toneBlocks, [&](const auto& block) {
      return std::ranges::any_of(vab.tonesOf(block.program), predicate);
    });
  };
  const auto anyProgram = [&vab](auto predicate) {
    return std::ranges::any_of(
        vab.toneBlocks, [&](const auto& block) { return predicate(vab.programs[block.program]); });
  };
  if (vab.header.pan != 64) {
    fields.emplace_back("bank pan");
  }
  if (vab.header.attr1 != 0 || vab.header.attr2 != 0) {
    fields.emplace_back("bank attr1/attr2");
  }
  if (anyProgram([](const auto& program) { return program.prior != 0; })) {
    fields.emplace_back("program priority");
  }
  if (anyProgram([](const auto& program) { return program.attr != 0; })) {
    fields.emplace_back("program attr");
  }
  if (anyTone([](const auto& tone) { return tone.prior != 0; })) {
    fields.emplace_back("tone priority");
  }
  if (anyTone(
          [](const auto& tone) { return (tone.mode & ~audio::ToneAttributes::ReverbMode) != 0; })) {
    fields.emplace_back("tone mode bits other than reverb");
  }
  if (anyTone([](const auto& tone) { return tone.vibW != 0 || tone.vibT != 0; })) {
    fields.emplace_back("vibrato");
  }
  if (anyTone([](const auto& tone) { return tone.porW != 0 || tone.porT != 0; })) {
    fields.emplace_back("portamento");
  }
  if (anyTone([](const auto& tone) { return tone.pbmin != tone.pbmax; })) {
    fields.emplace_back("pitch bend down range different from up");
  }
  YamlNode node = YamlNode::sequence();
  for (const auto field : fields) {
    node.append(quoted(std::string{field}));
  }
  return node;
}

// The game values of the sounds of a bank and the tones each keys on (sound.c: playSound,
// startSound). startSound takes block `program` of the VH as the program's tones, which holds
// because the sound banks number their programs without gaps; it keys on every tone of the block
// whose top key is the note.
YamlNode soundsNode(const audio::Vab& vab, const audio::SoundFile& file) {
  const bool perType =
      file.firstVabSlot >= FirstPerTypeVabSlot && file.lastVabSlot <= LastPerTypeVabSlot;
  YamlNode sounds = YamlNode::sequence();
  for (const auto& block : vab.toneBlocks) {
    if (perType && block.program != 0) {
      continue;
    }
    const auto tones = vab.tonesOf(block.program);
    std::map<int, std::vector<std::size_t>> byNote;
    for (std::size_t i = 0; i < tones.size(); ++i) {
      byNote[tones[i].max].push_back(i);
    }
    for (const auto& [note, indices] : byNote) {
      const int offset = note - SoundValueBaseNote;
      if (!perType && (offset < 0 || offset >= SoundValueNotes)) {
        continue;
      }
      const auto value =
          perType ? note : (static_cast<int>(block.program) * SoundValueNotes) + offset;
      YamlNode sound = YamlNode::mapping();
      sound.set("value", number(value));
      sound.set("program", number(block.program));
      sound.set("note", number(note));
      YamlNode toneList = YamlNode::sequence();
      for (const auto index : indices) {
        toneList.append(number(index));
      }
      sound.set("tones", std::move(toneList));
      sounds.append(std::move(sound));
    }
  }
  return sounds;
}

} // namespace dwe::dwx::sound
