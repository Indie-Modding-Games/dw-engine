#include "audio_extractors.hpp"

#include <AudioAdpcm.hpp>
#include <AudioMidi.hpp>
#include <AudioSeq.hpp>
#include <AudioSf2.hpp>
#include <AudioVab.hpp>
#include <AudioVabSf2.hpp>
#include <AudioVhb.hpp>
#include <AudioWav.hpp>
#include <CoreYaml.hpp>
#include <ExeTables.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <concepts>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "SoundBankPlace.hpp"
#include "SoundUsers.hpp"
#include "VabYaml.hpp"
#include "YamlScalars.hpp"
#include "asset_names.hpp"

namespace dwe::dwx {

namespace {

namespace audio = formats::audio;
namespace exe = formats::exe;
using core::YamlNode;
using sound::BankPlace;
using sound::ChipRate;
using sound::firstToneOfEachSample;
using sound::notInSoundFontNode;
using sound::playbackRate;
using sound::programsNode;
using sound::singleBankUse;
using sound::soundsNode;
using sound::trackUsersNode;
using sound::vabNode;
using yaml::number;
using yaml::numberPair;
using yaml::quoted;

// The block the sound library's tools put after a one-shot sample's end: flags 7 (a loop on itself)
// and every nibble 7. The voice is released before it gets there.
constexpr std::uint8_t TerminatorFlags = 0x07;
constexpr std::byte TerminatorNibbles{0x77};
// The music fonts align each SEQ to 4 bytes with the fill a debug heap leaves in memory it has not
// initialised.
constexpr std::size_t SeqAlignment = 4;
constexpr std::byte SeqAlignmentFill{0xCD};

// sound.c: seqPlay plays these tracks once and every other one forever.
bool playsOnce(std::size_t font, std::size_t track) {
  return (font == 0x1D && track != 1) ||
         ((font == 0x1E || font == 0x1F || font == 0x20) && track != 2);
}

core::Result<void> addOutput(Extraction& extraction, core::Result<assets::AssetId> assetId,
                             std::string_view extension, std::vector<std::byte> bytes) {
  if (!assetId) {
    return std::unexpected{assetId.error()};
  }
  extraction.outputs.push_back(OutputFile{
      .id = std::move(*assetId), .extension = std::string{extension}, .bytes = std::move(bytes)});
  return {};
}

core::Result<void> addYaml(Extraction& extraction, core::Result<assets::AssetId> id,
                           const YamlNode& node) {
  auto text = core::emitYaml(node);
  if (!text) {
    return std::unexpected{text.error()};
  }
  const auto bytes = std::as_bytes(std::span{*text});
  return addOutput(extraction, std::move(id), "yaml",
                   std::vector<std::byte>(bytes.begin(), bytes.end()));
}

// Reports the bytes from start to the end of `bytes` that nothing explained, unless they are all
// zero (padding).
void reportLeftover(Extraction& extraction, std::span<const std::byte> bytes, std::size_t start,
                    std::string_view what) {
  if (start >= bytes.size()) {
    return;
  }
  const auto rest = bytes.subspan(start);
  const auto nonZero =
      std::ranges::count_if(rest, [](std::byte value) { return value != std::byte{0}; });
  if (nonZero > 0) {
    extraction.unknowns.push_back(std::format("{}: {} bytes after 0x{:x}, {} of them not zero",
                                              what, rest.size(), start, nonZero));
  }
}

bool isTerminatorBlock(std::span<const std::byte> rest) {
  return rest.size() == audio::AdpcmBlockSize && rest[0] == std::byte{0} &&
         std::to_integer<std::uint8_t>(rest[1]) == TerminatorFlags &&
         std::ranges::all_of(rest.subspan(2),
                             [](std::byte value) { return value == TerminatorNibbles; });
}

bool isSeqAlignment(std::span<const std::byte> rest) {
  return rest.size() < SeqAlignment &&
         std::ranges::all_of(
             rest,
             [](std::byte value) { return value == SeqAlignmentFill || value == std::byte{0}; });
}

// The samples of a bank, decoded, indexed by sample number; anomalies go to the unknowns.
std::vector<audio::DecodedSample> decodeSamples(Extraction& extraction, const audio::Vhb& vhb,
                                                std::span<const audio::VagLocation> vags,
                                                const std::string& where) {
  std::vector<audio::DecodedSample> samples(audio::VabVagSlots);
  for (const auto& vag : vags) {
    const auto bytes = vhb.vb.subspan(vag.offset, vag.size);
    auto sample = audio::decodeAdpcm(bytes);
    const std::string name = std::format("{}, sample {}", where, vag.number);
    if (!sample.terminated) {
      extraction.unknowns.push_back(std::format("{}: no block ends it", name));
    }
    if (sample.reservedBlocks > 0) {
      extraction.unknowns.push_back(std::format(
          "{}: {} blocks use a reserved shift, filter or header bit", name, sample.reservedBlocks));
    }
    const auto rest = bytes.subspan(std::min(bytes.size(), sample.blocks * audio::AdpcmBlockSize));
    if (sample.terminated && !rest.empty() && !isTerminatorBlock(rest)) {
      extraction.unknowns.push_back(
          std::format("{}: {} bytes after its end block", name, rest.size()));
    }
    samples[vag.number] = std::move(sample);
  }
  return samples;
}

YamlNode seqNode(const audio::Seq& seq) {
  YamlNode node = YamlNode::mapping();
  node.set("resolution", number(seq.header.resolution));
  node.set("tempo", number(seq.header.tempo));
  node.set("rhythm", numberPair(seq.header.rhythmNumerator, seq.header.rhythmDenominator));
  node.set("events", number(seq.events.size()));
  node.set("ticks", number(seq.events.back().tick));
  const auto start =
      std::ranges::find(seq.events, audio::SeqEventType::LoopStart, &audio::SeqEvent::type);
  const auto end =
      std::ranges::find(seq.events, audio::SeqEventType::LoopEnd, &audio::SeqEvent::type);
  if (start != seq.events.end() && end != seq.events.end()) {
    YamlNode loop = YamlNode::mapping();
    loop.set("start_tick", number(start->tick));
    loop.set("end_tick", number(end->tick));
    loop.set("count", number(start->data1));
    node.set("loop", std::move(loop));
  }
  return node;
}

// Converts the SEQs of a music font to MIDI files and describes them.
core::Result<YamlNode> addTracks(Extraction& extraction, const BankPlace& place,
                                 const audio::Vhb& vhb, const GameTables* users) {
  YamlNode tracks = YamlNode::sequence();
  const auto seqs = audio::splitSeqBank(vhb.seqBank);
  if (!seqs) {
    extraction.unknowns.push_back(std::format("font {}: {}", place.font(), seqs.error().message));
    return tracks;
  }
  const auto ranges = audio::pitchBendRanges(vhb.vab);
  for (std::size_t track = 0; track < seqs->size(); ++track) {
    const auto seq = audio::readSeq((*seqs)[track]);
    if (!seq) {
      extraction.unknowns.push_back(
          std::format("font {} track {}: {}", place.font(), track, seq.error().message));
      continue;
    }
    if (!isSeqAlignment((*seqs)[track].subspan(seq->size))) {
      reportLeftover(extraction, (*seqs)[track], seq->size,
                     std::format("font {} track {} after its end event", place.font(), track));
    }
    for (const auto& event : seq->events) {
      if (event.type == audio::SeqEventType::Program && vhb.vab.programs[event.data1].tones == 0) {
        extraction.unknowns.push_back(
            std::format("font {} track {}: program change to the empty program {}", place.font(),
                        track, event.data1));
      }
    }
    const std::string file = std::format("track_{:02}", track);
    if (auto added =
            addOutput(extraction, place.asset(file), "mid", audio::convertSeqToMidi(*seq, ranges));
        !added) {
      return std::unexpected{added.error()};
    }
    YamlNode node = YamlNode::mapping();
    node.set("track", number(track));
    node.set("file", quoted(file + ".mid"));
    node.set("plays", YamlNode::scalar(playsOnce(place.font(), track) ? "once" : "forever"));
    node.set("seq", seqNode(*seq));
    if (users != nullptr) {
      node.set("used_by", trackUsersNode(place.font(), track, *users));
    }
    tracks.append(std::move(node));
  }
  return tracks;
}

// Writes a WAV of every sample of a sound bank at the rate of the first tone that plays it.
core::Result<YamlNode> addSampleWavs(Extraction& extraction, const BankPlace& place,
                                     std::span<const audio::VagLocation> vags,
                                     const std::vector<audio::DecodedSample>& samples,
                                     const audio::Vab& vab) {
  const auto firstTones = firstToneOfEachSample(vab);
  YamlNode list = YamlNode::sequence();
  for (const auto& vag : vags) {
    const auto& sample = samples[vag.number];
    const auto tone = firstTones.find(vag.number);
    const bool played = tone != firstTones.end();
    const std::uint32_t rate =
        played ? playbackRate(tone->second) : static_cast<std::uint32_t>(ChipRate);
    const std::string file = std::format("sample_{:03}", vag.number);
    auto wav =
        audio::writeWav(audio::WavSound{.pcm = sample.pcm,
                                        .sampleRate = rate,
                                        .loop = sample.loop,
                                        .unityNote = played ? tone->second.max : std::uint8_t{60}});
    if (auto added = addOutput(extraction, place.asset(file), "wav", std::move(wav)); !added) {
      return std::unexpected{added.error()};
    }
    YamlNode node = YamlNode::mapping();
    node.set("sample", number(vag.number));
    node.set("file", quoted(file + ".wav"));
    node.set("rate", number(rate));
    node.set("frames", number(sample.pcm.size()));
    if (sample.loop) {
      node.set("loop", numberPair(sample.loop->start, sample.loop->end));
    }
    if (!played) {
      node.set("played", YamlNode::scalar("false"));
    }
    if (vag.beyondCount) {
      node.set("beyond_count", YamlNode::scalar("true"));
    }
    list.append(std::move(node));
  }
  return list;
}

// Extracts one bank: its SoundFont, its samples or SEQs, and its YAML.
core::Result<void> extractBank(Extraction& extraction, std::span<const std::byte> bytes,
                               const BankPlace& place, const GameTables* users) {
  const auto vhb = audio::readVhb(bytes);
  if (!vhb) {
    extraction.unknowns.push_back(std::format("{}: {}", place.label(), vhb.error().message));
    return {};
  }
  reportLeftover(extraction, bytes, vhb->end, std::format("{} after its data", place.label()));
  const auto vags = audio::locateVags(vhb->vab, vhb->vb.size());
  if (!vags) {
    extraction.unknowns.push_back(std::format("{}: {}", place.label(), vags.error().message));
    return {};
  }
  const std::size_t vagsEnd = vags->empty() ? 0 : vags->back().offset + vags->back().size;
  reportLeftover(extraction, vhb->vb, vagsEnd,
                 std::format("{} VB after its samples", place.label()));
  const auto samples = decodeSamples(extraction, *vhb, *vags, place.label());

  std::string fontName{place.file->name};
  if (place.music()) {
    fontName = std::format("music font {:03}", place.font());
  } else if (place.entry) {
    fontName = std::format("{} entry {:03}", place.file->name, *place.entry);
  }
  const auto converted = audio::convertVabToSoundFont(vhb->vab, samples, fontName);
  if (!converted) {
    return std::unexpected{converted.error()};
  }
  auto soundFont = audio::writeSf2(converted->font);
  if (!soundFont) {
    return std::unexpected{soundFont.error()};
  }
  const std::string fontFile = place.music() ? "font" : "bank";
  if (auto added = addOutput(extraction, place.asset(fontFile), "sf2", std::move(*soundFont));
      !added) {
    return added;
  }

  YamlNode meta = YamlNode::mapping();
  meta.set("source", quoted(std::string{place.file->path}));
  if (place.entry) {
    meta.set("entry", number(*place.entry));
  }
  if (place.sectors) {
    meta.set("sectors", numberPair(place.sectors->first, place.sectors->count));
  }
  meta.set("loader", quoted(std::string{place.file->loader}));
  meta.set("vab_slots", numberPair(place.file->firstVabSlot, place.file->lastVabSlot));
  meta.set("soundfont", quoted(fontFile + ".sf2"));
  if (place.music()) {
    meta.set("font", number(place.font()));
  } else if (place.file->layout == audio::SoundFileLayout::Single) {
    meta.set("used_by", quoted(std::string{singleBankUse(place.file->name)}));
  } else if (users != nullptr) {
    meta.set("used_by", usedByNode(place, *users));
  }
  meta.set("vab", vabNode(vhb->vab));
  meta.set("programs", programsNode(vhb->vab));
  if (place.music()) {
    auto tracks = addTracks(extraction, place, *vhb, users);
    if (!tracks) {
      return std::unexpected{tracks.error()};
    }
    meta.set("tracks", std::move(*tracks));
  } else {
    meta.set("sounds", soundsNode(vhb->vab, *place.file));
    auto list = addSampleWavs(extraction, place, *vags, samples, vhb->vab);
    if (!list) {
      return std::unexpected{list.error()};
    }
    meta.set("samples", std::move(*list));
  }
  meta.set("not_in_soundfont", notInSoundFontNode(vhb->vab));
  meta.set("sloped_sustain_tones", number(converted->slopedSustains));
  return addYaml(extraction, place.asset(std::format("{}_meta", fontFile)), meta);
}

// The entries of a packed file. ESALL's come from MAP_SOUND_PARA, in 1 KB units (sound.c:
// loadMapSounds).
core::Result<std::vector<audio::SectorRange>> entriesOf(const audio::SoundFile& file,
                                                        const GameTables* users) {
  if (file.layout == audio::SoundFileLayout::FixedStride) {
    return audio::fixedStrideEntries(file);
  }
  if (users == nullptr) {
    return core::fail(
        "the executable's tables are not known, and they hold the slices of this file");
  }
  std::vector<audio::SectorRange> entries;
  entries.reserve(users->tables.mapSoundPara.size());
  for (const auto& para : users->tables.mapSoundPara) {
    entries.push_back(
        audio::SectorRange{.first = para.sectorId / 2U, .count = para.sectorCount / 2U});
  }
  return entries;
}

} // namespace

bool handlesSoundFile(std::string_view path) {
  return audio::findSoundFile(path) != nullptr;
}

core::Result<Extraction> extractSoundFile(const Disc& disc, const formats::disc::IsoFile& file) {
  const audio::SoundFile* soundFile = audio::findSoundFile(file.path);
  if (soundFile == nullptr) {
    return core::fail("not a sound file");
  }
  const auto bytes = formats::disc::readIsoFile(disc.source(), file);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  const GameTables* users = disc.tables();
  Extraction extraction;
  if (users == nullptr) {
    extraction.notes.emplace_back(
        "the executable's tables are not known: who uses each bank is not written");
  }
  if (soundFile->layout == audio::SoundFileLayout::Single) {
    if (auto done = extractBank(extraction, *bytes,
                                BankPlace{.file = soundFile, .entry = {}, .sectors = {}}, users);
        !done) {
      return std::unexpected{done.error()};
    }
    return extraction;
  }

  const auto entries = entriesOf(*soundFile, users);
  if (!entries) {
    return std::unexpected{entries.error()};
  }
  const auto parts = audio::splitSoundFile(*bytes, *entries);
  if (!parts) {
    return std::unexpected{parts.error()};
  }
  std::size_t covered = 0;
  for (std::size_t i = 0; i < parts->size(); ++i) {
    const auto& range = (*entries)[i];
    if (range.first * audio::SoundSectorSize != covered) {
      extraction.unknowns.push_back(std::format(
          "entry {} starts at sector {}, not where the one before ends", i, range.first));
    }
    covered = std::max(covered, std::size_t{range.first + range.count} * audio::SoundSectorSize);
    const BankPlace place{.file = soundFile, .entry = i, .sectors = range};
    if (auto done = extractBank(extraction, (*parts)[i], place, users); !done) {
      return std::unexpected{done.error()};
    }
  }
  reportLeftover(extraction, *bytes, covered, "after the last entry");
  return extraction;
}

} // namespace dwe::dwx
