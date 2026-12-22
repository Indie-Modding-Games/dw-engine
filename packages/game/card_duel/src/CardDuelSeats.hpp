#pragma once

#include <CoreError.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
}

// How a card pack dresses the duel table: duel/seats.yaml, schema
// packages/content/schemas/duel_seats.schema.json.
namespace dwe::game::card_duel {

inline constexpr std::string_view SeatsAssetId = "duel/seats";

// A duellist's place: the table's theme, the back of its cards and its portrait, by name, and the
// card whose face stands in for a missing portrait; what is empty is left to the default.
struct DuelSeat {
  std::string theme;
  std::string back;
  std::string portrait;
  std::optional<std::uint16_t> face;
};

struct DuelSeats {
  DuelSeat player;
  DuelSeat rival;
  std::map<std::uint16_t, DuelSeat> decks;

  // The rival's seat with the preset deck it plays; what the deck leaves out is `rival`'s.
  [[nodiscard]] DuelSeat rivalWith(std::optional<std::uint16_t> deck) const;
};

core::Result<DuelSeats> parseDuelSeats(std::string_view yaml);

// The seats of the mounted packs; the built-in ones when no pack has duel/seats.
core::Result<DuelSeats> loadDuelSeats(const assets::VirtualFileSystem& vfs);

} // namespace dwe::game::card_duel
