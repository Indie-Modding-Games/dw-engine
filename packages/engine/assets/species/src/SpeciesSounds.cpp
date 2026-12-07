#include <AssetId.hpp>
#include <AssetsSound.hpp>
#include <AssetsSpeciesSounds.hpp>
#include <SpeciesSounds.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace dwe::species {

namespace {

constexpr std::string_view OggExtension = ".ogg";
// EffectBank plays a note at its tone's root at the chip's rate, in 16ths of a semitone.
constexpr double ChipRate = 44100.0;
constexpr int StepsPerSemitone = 16;
constexpr int StepsPerOctave = 12 * StepsPerSemitone;
constexpr int FineTunePerStep = 8;
constexpr int Note = 64;

core::Result<std::uint32_t> checkSound(const assets::FileSystem& files,
                                       const std::filesystem::path& root, std::string_view file,
                                       const SpeciesSoundLimits& limits) {
  if (!file.ends_with(OggExtension)) {
    return core::fail(std::format("{} is no .ogg file", file));
  }
  if (auto id = assets::AssetId::parse(file.substr(0, file.size() - OggExtension.size())); !id) {
    return core::fail(std::format("{}: its name may only use a-z, 0-9, _ and /", file));
  }
  auto size = files.fileSize(root / file);
  if (!size) {
    return std::unexpected{size.error()};
  }
  if (*size > limits.maxBytes) {
    return core::fail(std::format("{} is bigger than {} bytes", file, limits.maxBytes));
  }
  auto sound = files.readFile(root / file).and_then([](const std::vector<std::byte>& bytes) {
    return assets::decodeOpus(bytes);
  });
  if (!sound) {
    return core::fail(std::format("{} does not decode: {}", file, sound.error().message));
  }
  const double seconds = static_cast<double>(sound->pcm.size()) /
                         std::max<double>(sound->channels, 1.0) / sound->sampleRate;
  if (seconds > limits.maxSeconds) {
    return core::fail(
        std::format("{} lasts {:.1f} s, more than {} s", file, seconds, limits.maxSeconds));
  }
  const std::uint32_t rate = sound->sourceRate != 0 ? sound->sourceRate : sound->sampleRate;
  if (rate < limits.minRate || rate > limits.maxRate) {
    return core::fail(std::format("{} was recorded at {} Hz, not {} to {}", file, rate,
                                  limits.minRate, limits.maxRate));
  }
  return rate;
}

std::string yamlQuoted(std::string_view text) {
  std::string out{"\""};
  for (const char c : text) {
    if (c == '"' || c == '\\') {
      out += '\\';
    }
    out += c;
  }
  return out + '"';
}

// The tone that plays a sample recorded at `rate` at its own pitch: its root and fine tune.
std::string toneOf(std::size_t index, std::uint32_t rate) {
  const auto steps = static_cast<int>(std::lround(StepsPerOctave * std::log2(rate / ChipRate)));
  const int semitones = static_cast<int>(
      std::floor(static_cast<double>(steps) / static_cast<double>(StepsPerSemitone)));
  const int fineTune = (steps - (semitones * StepsPerSemitone)) * FineTunePerStep;
  return std::format("  - {{tone: {}, center: {}, shift: {}, volume: 127, pan: 64, sample: {}, "
                     "adsr: \"80ff 5fde\"}}\n",
                     index, Note - semitones, fineTune, index + 1);
}

} // namespace

CheckedSpeciesSounds checkSpeciesSounds(const assets::FileSystem& files,
                                        const std::filesystem::path& root,
                                        std::span<const std::string> listed,
                                        const SpeciesSounds& sounds,
                                        const SpeciesSoundLimits& limits) {
  CheckedSpeciesSounds checked;
  for (const auto& [key, file] : sounds.files) {
    if (!std::ranges::contains(listed, file)) {
      checked.problems.push_back({.key = key, .why = std::format("{} is not in the folder", file)});
      continue;
    }
    auto rate = checkSound(files, root, file, limits);
    if (!rate) {
      checked.problems.push_back({.key = key, .why = rate.error().message});
      continue;
    }
    checked.files.push_back({.key = key, .file = file, .rate = *rate});
  }
  return checked;
}

std::string speciesSoundBank(std::span<const SpeciesSoundFile> files,
                             const std::optional<std::string>& like) {
  std::string yaml = "vab: {master_volume: 127}\n";
  if (like) {
    yaml += std::format("like: {}\n", yamlQuoted(*like));
  }
  if (files.empty()) {
    return yaml + "programs: []\nsamples: []\nsounds: []\n";
  }
  yaml += "programs:\n- program: 0\n  master_volume: 127\n  pan: 64\n  tones:\n";
  for (std::size_t i = 0; i < files.size(); ++i) {
    yaml += toneOf(i, files[i].rate);
  }
  yaml += "samples:\n";
  for (std::size_t i = 0; i < files.size(); ++i) {
    yaml += std::format("- {{sample: {}, file: {}, rate: {}}}\n", i + 1, yamlQuoted(files[i].file),
                        files[i].rate);
  }
  yaml += "sounds:\n";
  for (std::size_t i = 0; i < files.size(); ++i) {
    const assets::SpeciesSoundEvent* event = assets::findSpeciesSoundEvent(files[i].key);
    if (event != nullptr) {
      yaml += std::format("- {{value: {}, program: 0, note: {}, tones: [{}]}}\n", event->value,
                          Note, i);
    }
  }
  return yaml;
}

} // namespace dwe::species
