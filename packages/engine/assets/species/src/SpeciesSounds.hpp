#pragma once

#include <CoreError.hpp>
#include <FileSystem.hpp>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::species {

// The bank of a species' own sounds, in its asset folder (speciesSoundBank).
inline constexpr std::string_view SpeciesSoundBankFile = "bank_meta.yaml";

// species.yaml `sounds` (apps/docs/modding/species.md#sounds): the species' own Ogg Opus files by
// sound key (assets::SpeciesSoundEvents) and the base species whose banks give the rest.
struct SpeciesSounds {
  std::optional<std::string> like{};
  std::map<std::string, std::string, std::less<>> files{};

  friend bool operator==(const SpeciesSounds&, const SpeciesSounds&) = default;
};

// What one sound file may be. The rate is the one its Opus header says it was recorded at.
struct SpeciesSoundLimits {
  std::uint64_t maxBytes = std::uint64_t{1024} * 1024;
  double maxSeconds = 10.0;
  std::uint32_t minRate = 8000;
  std::uint32_t maxRate = 48000;
};

// A sound file that plays: its key, its file and the rate it was recorded at.
struct SpeciesSoundFile {
  std::string key{};
  std::string file{};
  std::uint32_t rate = 0;

  friend bool operator==(const SpeciesSoundFile&, const SpeciesSoundFile&) = default;
};

// A sound left out, and why: the species plays the borrowed or the generic one instead.
struct SpeciesSoundProblem {
  std::string key{};
  std::string why{};

  friend bool operator==(const SpeciesSoundProblem&, const SpeciesSoundProblem&) = default;
};

struct CheckedSpeciesSounds {
  std::vector<SpeciesSoundFile> files{};
  std::vector<SpeciesSoundProblem> problems{};
};

// Checks each sound file of a folder: listed, an .ogg, within the limits and an Opus stream that
// decodes.
CheckedSpeciesSounds checkSpeciesSounds(const assets::FileSystem& files,
                                        const std::filesystem::path& root,
                                        std::span<const std::string> listed,
                                        const SpeciesSounds& sounds,
                                        const SpeciesSoundLimits& limits = {});

// The bank_meta.yaml of a species' own sounds, which goes next to its files in its pack: one
// sound per file at its key's value, played at the rate it was recorded at, and `like`.
std::string speciesSoundBank(std::span<const SpeciesSoundFile> files,
                             const std::optional<std::string>& like);

} // namespace dwe::species
