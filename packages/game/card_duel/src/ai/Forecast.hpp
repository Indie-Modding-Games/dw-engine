#pragma once

#include <CardDuelState.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

// The computer's look-ahead: every support card of both hands against every attack, each one a
// quiet battle on a copy of the table.
namespace dwe::game::card_duel::ai {

// Hand slots 0-3, then slot 4: the card already played (or none).
inline constexpr std::size_t ForecastSlots = HandSize + 1;
inline constexpr std::size_t PlayedSlot = HandSize;

struct ForecastHp {
  std::int32_t own = 0;
  std::int32_t foe = 0;
};

// AlwaysWins: every battle of the attack knocks the foe out; Safe: some leave both standing and
// none knocks the computer out without a knockout of the foe; CanLose: the rest.
enum class Outlook : std::int8_t { CanLose = -1, AlwaysWins, Safe };

struct AttackForecast {
  Outlook outlook = Outlook::AlwaysWins;
  std::int32_t totalOwn = 0;
  std::int32_t totalFoe = 0;
  // [own slot][foe slot][foe attack]: the HP each one has after the battle.
  std::array<std::array<std::array<ForecastHp, AttackCount>, ForecastSlots>, ForecastSlots> hp{};
};

using BattleForecast = std::array<AttackForecast, AttackCount>;

[[nodiscard]] CardRef slotCard(const PlayerState& player, std::size_t slot);
// A slot the look-ahead plays: the played slot always, a hand slot with a creature or option card.
[[nodiscard]] bool forecastSlot(const PlayerState& player, std::size_t slot);

// Empty when a side has no active creature.
[[nodiscard]] std::optional<BattleForecast> forecastBattles(const DuelState& state,
                                                            std::uint8_t self);

} // namespace dwe::game::card_duel::ai
