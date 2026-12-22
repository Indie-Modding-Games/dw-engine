#pragma once

#include <CoreError.hpp>
#include <MemoryImage.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// The card game's tables in its duel overlay, read at the addresses the decomp gives for each
// release (apps/docs/formats/card-duel.md).
namespace dwe::formats::duel {

// Where the tables are in one release. Addresses are the console's.
struct DuelLayout {
  std::string_view version;
  std::uint32_t overlayLoad = 0; // where the overlays of P.DRV load
  // Duel overlay (KAWSEG.BIN in P.DRV): lists of s16 card ids.
  std::uint32_t pileEffectCards = 0;
  std::uint32_t voidingCards = 0;
  std::uint32_t recoveryCards = 0;
  std::uint32_t reviveCards = 0;
  std::size_t pileEffectCount = 0;
  std::size_t voidingCount = 0;
  std::size_t recoveryCount = 0;
  std::size_t reviveCount = 0;
};

// The layout of a release by its version id ("us"), or nothing when its tables are not located.
std::optional<DuelLayout> findDuelLayout(std::string_view version);

struct DuelBattleTables {
  std::vector<std::int16_t> pileEffectCards;
  std::vector<std::int16_t> voidingCards;
  std::vector<std::int16_t> recoveryCards;
  std::vector<std::int16_t> reviveCards;
};

core::Result<DuelBattleTables> readDuelBattleTables(const exe::MemoryImage& overlay,
                                                    const DuelLayout& layout);

} // namespace dwe::formats::duel
