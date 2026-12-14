#pragma once

#include <BattleBoostedMoves.hpp>
#include <BattleRules.hpp>
#include <CoreError.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class MoveTable;
} // namespace dwe::assets

namespace dwe::game::battle {

// Where a move reaches (MOVE_DATA range).
enum class MoveRange : std::uint8_t { None = 0, Melee = 1, Ranged = 2, Area = 3, Self = 4 };

// What a move can leave on whoever it hits (MOVE_DATA status).
enum class StatusEffect : std::uint8_t {
  None = 0,
  Poison = 1,
  Confusion = 2,
  Stun = 3,
  Flatten = 4
};

// The bits of MOVE_DATA's flags byte (move.h: unk3).
inline constexpr std::int32_t NeedsTargetFlag = 1;
inline constexpr std::int32_t SharedCooldownFlag = 2;

// The percentages a support move raises (battle_main.c: BTL_applyBuffMove).
struct BuffPercents {
  std::int32_t offense = 0;
  std::int32_t defense = 0;
  std::int32_t speed = 0;
};

// What a support technique heals (the move table's `support:`, an engine addition).
struct HealSupport {
  std::int32_t percent = 0;
  // The fighter of the caster's side with the least HP left instead of the caster.
  bool ally = false;
  std::int32_t aiBelowPercent = 100;
};

// What the engine adds to a move from a pack's table (assets::MoveAdditions).
struct BattleMoveAdditions {
  // A finisher whose hit rolls as a technique's (the table's `dodgeable:`).
  bool dodgeable = false;
  std::optional<HealSupport> heal;
  // The move whose effect it plays (the table's `effect:`, else its own id).
  std::string effect;
};

// A move as the battle uses it: the table's numbers with the battle section's reading of them.
struct BattleMove {
  std::string id;
  std::int32_t index = 0;
  std::int32_t power = 0;
  // The MP it costs, before the partner's discounts.
  std::int32_t mpCost = 0;
  // The squared distance a ranged move is used from.
  std::int64_t distanceSquared = 0;
  MoveRange range = MoveRange::None;
  std::int32_t special = 0;
  StatusEffect status = StatusEffect::None;
  std::int32_t accuracy = 0;
  std::int32_t statusChance = 0;
  std::int32_t iframes = 0;
  bool needsTarget = false;
  bool sharedCooldown = false;
  bool finisher = false;
  bool counter = false;
  bool learnable = false;
  // A partner's boosted technique (MoveCatalog::addBoosted).
  bool boosted = false;
  std::optional<std::array<std::int32_t, 3>> learnChances;
  std::optional<BuffPercents> buff;
  BattleMoveAdditions added;
};

// Whether the move raises or heals instead of only striking.
[[nodiscard]] inline bool supports(const BattleMove& move) {
  return move.buff.has_value() || move.added.heal.has_value();
}

// Which move of the catalog: an index into it.
using MoveRef = std::size_t;

// The moves table read for battle.
class MoveCatalog {
public:
  // Builds the catalog; every move the battle section names must be in the table.
  static core::Result<MoveCatalog> build(const assets::MoveTable& table, const BattleRules& rules);

  [[nodiscard]] const BattleMove& at(MoveRef move) const { return moves_.at(move); }
  [[nodiscard]] std::optional<MoveRef> find(std::string_view id) const;
  [[nodiscard]] std::size_t size() const { return moves_.size(); }
  // The move a flattened fighter shoots.
  [[nodiscard]] MoveRef flattenedShot() const { return flattenedShot_; }
  // The moves learned along with another one (utils2.c: learnMove).
  [[nodiscard]] std::vector<MoveRef> learnedWith(MoveRef move) const;
  // A copy of a move with its own power and invulnerable frames, for one fighter (a ruleset's
  // species patches): the same id and number, after every move of the table, so find() and the
  // lookups by number keep returning the table's.
  MoveRef addVariant(MoveRef move, std::optional<std::int32_t> power,
                     std::optional<std::int32_t> iframes);
  // A copy of a move with the boosted power and MP cost (BoostedMoveRules), for a partner whose
  // species is better at it; like addVariant, find() keeps returning the table's.
  MoveRef addBoosted(MoveRef move, const BoostedMoveRules& rules);

private:
  std::vector<BattleMove> moves_;
  MoveRef flattenedShot_ = 0;
  std::vector<std::pair<MoveRef, MoveRef>> learnedTogether_;
};

} // namespace dwe::game::battle
