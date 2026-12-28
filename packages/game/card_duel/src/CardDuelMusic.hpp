#pragma once

#include <CoreError.hpp>

#include <map>
#include <string>
#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
}

// The duel table's own music: duel/music.yaml of a card pack, schema
// packages/content/schemas/duel_music.schema.json.
namespace dwe::game::card_duel {

inline constexpr std::string_view MusicAssetId = "duel/music";

// The music of a table, as assets, both parts of one length: `calm` is whole and always sounds, and
// `tense` is only what a duel near its end adds to it. What is empty is silence.
struct DuelTrack {
  std::string calm;
  std::string tense;
};

struct DuelMusic {
  // The ends of a duel the player wins or loses, played once.
  std::string won;
  std::string lost;
  // The track of a table without one of its own.
  std::string byDefault;
  std::map<std::string, DuelTrack, std::less<>> tracks;
  // A table's theme (DuelSeat::theme) and the name of its track.
  std::map<std::string, std::string, std::less<>> themes;

  // Silent without tracks.
  [[nodiscard]] DuelTrack trackFor(std::string_view theme) const;
};

core::Result<DuelMusic> parseDuelMusic(std::string_view yaml);

// The music of the mounted packs, empty when no pack has duel/music.
core::Result<DuelMusic> loadDuelMusic(const assets::VirtualFileSystem& vfs);

} // namespace dwe::game::card_duel
