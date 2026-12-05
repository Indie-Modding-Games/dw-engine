#pragma once

#include <AssetId.hpp>
#include <AudioVhb.hpp>
#include <CoreError.hpp>

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include "asset_names.hpp"

namespace dwe::dwx::sound {

constexpr std::string_view MusicFile = "faall";

// Where a bank is in its file and the names of its outputs.
struct BankPlace {
  const formats::audio::SoundFile* file = nullptr;
  std::optional<std::size_t> entry; // in a packed file; the map sound id for ESALL
  std::optional<formats::audio::SectorRange> sectors;

  [[nodiscard]] bool music() const { return file->name == MusicFile; }
  // The game's music font number: FAALL entry + 1 (sound.c: loadMusicFont).
  [[nodiscard]] std::size_t font() const { return entry.value_or(0) + 1; }

  [[nodiscard]] core::Result<assets::AssetId> asset(std::string_view leaf) const {
    return music() ? names::musicAsset(font(), leaf) : names::soundAsset(file->name, entry, leaf);
  }

  [[nodiscard]] std::string label() const {
    return entry ? std::format("entry {}", *entry) : std::string{"bank"};
  }
};

} // namespace dwe::dwx::sound
