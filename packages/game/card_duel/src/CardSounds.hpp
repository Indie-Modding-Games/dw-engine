#pragma once

#include <CoreError.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
}

// What the cards' movements sound like: duel/sounds.yaml, schema
// packages/content/schemas/duel_sounds.schema.json.
namespace dwe::game::card_duel {

inline constexpr std::string_view SoundsAssetId = "duel/sounds";

struct CardSound {
  std::string name;
  // From 0 to 1.
  float volume = 1.0F;
  // One or more sounds, as assets, that take turns.
  std::vector<std::string> files;
};

core::Result<std::vector<CardSound>> parseCardSounds(std::string_view yaml);

// The sounds of the mounted packs, none when no pack has duel/sounds.
core::Result<std::vector<CardSound>> loadCardSounds(const assets::VirtualFileSystem& vfs);

} // namespace dwe::game::card_duel
