#pragma once

#include <Battle.hpp>
#include <BattleFighters.hpp>
#include <BattleMoveBook.hpp>
#include <BattleRequests.hpp>
#include <BattleTables.hpp>
#include <InventoryUse.hpp>
#include <SessionSystem.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::game::versus {
struct VersusFighter;
} // namespace dwe::game::versus

namespace dwe::session {

class InventoryAdapter;
class WorldWeather;

struct BattleAdapterDesc {
  // The mounted packs, for data/digimon and data/moves; they must outlive the adapter.
  const assets::VirtualFileSystem* files = nullptr;
  // Tables already built (tests); otherwise they are read once from the ruleset's tables.
  std::optional<assets::DigimonTable> digimon;
  std::optional<assets::MoveTable> moves;
  // Where the bits go, and what a defeat takes; without it they are lost. It must
  // outlive the adapter.
  InventoryAdapter* inventory = nullptr;
};

// Glues the battle system to the partner (apps/docs/reference/battle.md): its tables and rules,
// the partner's moves, the fighters a battle starts with, and the battles it starts and finishes.
class BattleAdapter final : public SessionSystem {
public:
  explicit BattleAdapter(BattleAdapterDesc desc);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;

  template <class Self>
  [[nodiscard]] auto& tables(this Self& self) {
    return std::forward_like<Self&>(self.tables_);
  }
  template <class Self>
  [[nodiscard]] auto& moveBook(this Self& self) {
    return std::forward_like<Self&>(self.book_);
  }
  template <class Self>
  [[nodiscard]] auto& fighters(this Self& self) {
    return std::forward_like<Self&>(self.fighters_);
  }

  // Starts a battle with the partner (or the request's visitor), at the clock's minute, seeded from
  // the session's random numbers.
  core::Result<game::battle::Battle> start(GameSession& session, BattleRequest request);
  // Changes each request start takes before it builds the battle (a resident challenge's stats).
  void setRequestAdjuster(std::function<void(const GameSession&, BattleRequest&)> adjust) {
    start_.adjust = std::move(adjust);
  }
  // The weather a field battle takes (the weather_effects option); none: no weather in battles.
  void attachWeather(const WorldWeather* weather) { start_.weather = weather; }
  // Starts one battle of a versus series between the host's partner (1P, the battle's partner)
  // and the guest's (2P, its rival), with the rules' clock, the seed and the boosted techniques
  // both machines agreed on. Nothing of the session takes part, so both machines build the same
  // battle.
  core::Result<game::battle::Battle> startVersus(const game::versus::VersusFighter& host,
                                                 const game::versus::VersusFighter& guest,
                                                 const VersusPlacement& placement,
                                                 std::uint64_t seed, bool boosted) const;
  // An oracle run (--original-rolls): the battles from here on roll with the original's generator
  // from this state instead (game::battle::Battle::useOriginalRolls).
  void useOriginalRolls(std::optional<std::uint32_t> state) { start_.originalRolls = state; }
  // Gives a finished battle's result to the partner, the bag and the moves, and asks for the
  // autosaves of the battle's end, a recruit and a tournament.
  core::Result<BattleAftermath> finish(GameSession& session,
                                       const game::battle::BattleResult& result);
  // A visitor's battle ended (BattleRequest::visitor): the world's part of the result only. The
  // bits go to this game's bag and the drops land on its map; what the partner gets (stats, care,
  // time, lives, moves) is the visitor's own game's to apply, and a defeat takes nothing from this
  // bag.
  core::Result<BattleAftermath> finishVisitor(GameSession& session,
                                              const game::battle::BattleResult& result);
  // Throws one of an item of the bag at the partner (inventory.c: selectOptionMenu, main.c:
  // startThrowingItem): only while the battle's bag is available; the item is consumed at once and
  // its effect lands with the throw. The outcome says when the item was not thrown (not in the bag,
  // not usable in battle).
  core::Result<game::inventory::UseResult> throwItem(game::battle::Battle& battle,
                                                     assets::ItemHandle item) const;
  // The same from a co-op battle where this player's partner is `thrower` (the partner or an
  // ally), at `target`.
  core::Result<game::inventory::UseResult> throwItem(game::battle::Battle& battle,
                                                     assets::ItemHandle item,
                                                     game::battle::FighterId thrower,
                                                     game::battle::FighterId target) const;

private:
  // What start() takes besides the request.
  struct StartHooks {
    std::optional<std::uint32_t> originalRolls;
    const WorldWeather* weather = nullptr;
    std::function<void(const GameSession&, BattleRequest&)> adjust;
  };

  InventoryAdapter* inventory_;
  BattleTables tables_;
  BattleMoveBook book_;
  BattleFighters fighters_;
  StartHooks start_;
};

} // namespace dwe::session
