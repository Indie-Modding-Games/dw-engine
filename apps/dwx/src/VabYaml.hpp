#pragma once

#include <AudioSeq.hpp>
#include <AudioVab.hpp>
#include <AudioVhb.hpp>
#include <CoreYaml.hpp>

#include <cstddef>
#include <cstdint>
#include <map>

// The YAML that describes a sound bank's VAB: its raw fields, its programs, its tones and what the
// game plays from it.
namespace dwe::dwx::sound {

constexpr double ChipRate = 44100.0;

std::map<std::size_t, formats::audio::ToneAttributes>
firstToneOfEachSample(const formats::audio::Vab& vab);
std::uint32_t playbackRate(const formats::audio::ToneAttributes& tone);
core::YamlNode vabNode(const formats::audio::Vab& vab);
core::YamlNode programsNode(const formats::audio::Vab& vab);
core::YamlNode notInSoundFontNode(const formats::audio::Vab& vab);
core::YamlNode soundsNode(const formats::audio::Vab& vab, const formats::audio::SoundFile& file);

} // namespace dwe::dwx::sound
