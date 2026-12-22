#include <ByteReader.hpp>
#include <DuelTables.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <tuple>
#include <utility>

namespace dwe::formats::duel {

namespace {

// The US release, SLUS_013.28: the addresses of config/us/symbols*.txt in the decomp.
constexpr DuelLayout UsLayout{.version = "us",
                              .overlayLoad = 0x801DDF38,
                              .pileEffectCards = 0x801FB9A8,
                              .voidingCards = 0x801FB9D8,
                              .recoveryCards = 0x801FB9E4,
                              .reviveCards = 0x801FBA28,
                              .pileEffectCount = 24,
                              .voidingCount = 5,
                              .recoveryCount = 33,
                              .reviveCount = 4};

constexpr std::array Layouts{UsLayout};

core::Result<std::vector<std::int16_t>> cardList(const exe::MemoryImage& image,
                                                 std::uint32_t address, std::size_t count,
                                                 std::string_view what) {
  const auto bytes = image.bytesAt(address, count * 2);
  if (!bytes) {
    return core::fail(std::format("{} at 0x{:08x}: {}", what, address, bytes.error().message));
  }
  const ByteReader reader{*bytes};
  std::vector<std::int16_t> cards;
  for (std::size_t i = 0; i < count; ++i) {
    cards.push_back(static_cast<std::int16_t>(*reader.u16(i * 2)));
  }
  return cards;
}

} // namespace

std::optional<DuelLayout> findDuelLayout(std::string_view version) {
  const auto found = std::ranges::find(Layouts, version, &DuelLayout::version);
  return found == Layouts.end() ? std::nullopt : std::optional{*found};
}

core::Result<DuelBattleTables> readDuelBattleTables(const exe::MemoryImage& overlay,
                                                    const DuelLayout& layout) {
  DuelBattleTables tables;
  const std::array lists{std::tuple{layout.pileEffectCards, layout.pileEffectCount,
                                    &tables.pileEffectCards,
                                    std::string_view{"the pile effect cards"}},
                         std::tuple{layout.voidingCards, layout.voidingCount, &tables.voidingCards,
                                    std::string_view{"the voiding cards"}},
                         std::tuple{layout.recoveryCards, layout.recoveryCount,
                                    &tables.recoveryCards, std::string_view{"the recovery cards"}},
                         std::tuple{layout.reviveCards, layout.reviveCount, &tables.reviveCards,
                                    std::string_view{"the revive cards"}}};
  for (const auto& [address, count, out, what] : lists) {
    auto cards = cardList(overlay, address, count, what);
    if (!cards) {
      return std::unexpected{cards.error()};
    }
    *out = std::move(*cards);
  }
  return tables;
}

} // namespace dwe::formats::duel
