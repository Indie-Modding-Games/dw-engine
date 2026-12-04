#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/move_table.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/combatant.hpp>
#include <dwe/game/battle/moves.hpp>
#include <dwe/game/battle/rules.hpp>
#include <dwe/game/inventory/stacking.hpp>
#include <dwe/game/inventory/use.hpp>
#include <dwe/game/partner/state.hpp>
#include <dwe/session/partner_moves.hpp>
#include <dwe/session/session_system.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::game::versus {
struct VersusFighter;
} // namespace dwe::game::versus

namespace dwe::session {

class InventoryAdapter;

// The save section of the partner's moves.
inline constexpr std::string_view MovesSaveName = "moves";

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

// A tournament match's songs: the arena's font (std_setup.c: STD_initializeTournament, STD_MUSIC)
// and its tracks for the fight (STD_combatMain) and the won or lost match (STD_deinitializeCombat).
struct MatchMusic {
  std::int64_t font = 0;
  std::int64_t fight = 0;
  std::int64_t won = 0;
  std::int64_t lost = 0;

  // The track the match's end plays: the won match's or the lost one's, none after a draw
  // (STD_deinitializeCombat(1, 1) plays nothing).
  [[nodiscard]] std::optional<std::int64_t> endTrack(game::battle::Outcome outcome,
                                                     bool draw) const {
    if (draw) {
      return std::nullopt;
    }
    return outcome == game::battle::Outcome::Victory ? won : lost;
  }
};

// A partner from another game that fights in this one's world: a co-op guest's
// (apps/docs/architecture/multiplayer.md, §6 decision 3), as its own game has it. The adapter
// builds its fighter from this game's tables, as it builds the partner's.
struct VisitingPartner {
  std::string species;
  // The stats in the original's order (StatBlock), and HP and MP now.
  game::partner::StatBlock stats;
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  std::int32_t chargeMode = 0;
  // The positions of its species' moves equipped in the four places.
  std::array<std::optional<MoveSlot>, game::battle::EquippedSlots> equipped{};
  game::battle::PartnerCondition condition;
  game::battle::Stance startStance = game::battle::Stance::Aggressive;
};

// Another player's partner fighting beside the partner in a co-op battle
// (apps/docs/architecture/coop-combat.md §4.1): a guest's visiting partner, or none for this
// session's own (the host's partner joining a guest's battle); where it and its player stand, and
// that player's id.
struct BattleAlly {
  std::optional<VisitingPartner> visitor;
  game::battle::Point partner;
  game::battle::Point tamer;
  std::uint8_t owner = 0;
};

// A co-op friendly duel's other side (apps/docs/architecture/coop-combat.md, "Friendly duels"):
// another player's partner as the battle's commanded rival, where it stands, and its player.
struct BattleDuel {
  VisitingPartner rival;
  game::battle::Point position;
  std::uint8_t owner = 0;
};

// A battle the game or a script starts: everything but the partner, which the adapter builds from
// the session.
struct BattleRequest {
  std::vector<game::battle::Combatant> enemies;
  bool scripted = false;
  bool tamerless = false;
  std::string map;
  // Where the tamer and the partner stand on the field when it starts, in world axes, as the
  // enemies' positions.
  game::battle::Point tamer;
  game::battle::Point partner;
  game::battle::BattleKind kind = game::battle::BattleKind::Normal;
  // A tournament match's clock in seconds (game::battle::BattleSetup::timeLimit).
  std::optional<std::int32_t> timeLimit;
  // The resident that joins the city if the partner wins; the session decides it (the story's
  // recruit triggers).
  std::optional<std::string> recruitOnVictory;
  // A tournament match's own songs instead of the battle's (none: the battle's).
  std::optional<MatchMusic> matchMusic;
  // The story named its enemies (btl.c: loadBattleData's IS_PREDEFINED_BATTLE, the script's
  // variable 250 at 1): it plays the event battle theme unless its first enemy is the boss.
  bool predefined = false;
  // Another game's partner fights instead of this session's (a co-op guest's battle): the session's
  // partner takes no part, and finishVisitor gives the result back.
  std::optional<VisitingPartner> visitor;
  // A co-op battle's other partners (game::battle::BattleSetup::allies), in their order.
  std::vector<BattleAlly> allies;
  // A co-op battle's difficulty (game::battle::BattleSetup::coopScaling); off outside co-op.
  game::battle::CoopScaling coopScaling;
  // A friendly duel: the rival is the one enemy, and nothing of the session hears of the battle.
  std::optional<BattleDuel> duel;
};

// Where a versus battle's two fighters stand, on which map, and the spot off the field the
// fighters walk around, as the player stands in other battles (no one stands there in a versus).
struct VersusPlacement {
  std::string map;
  game::battle::Point host;
  game::battle::Point guest;
  game::battle::Point bystander;
};

// Where both machines place the fighters without an arena's start: no map, the rules' arena radius
// holds them, the host's fighter south and the guest's north, and nobody standing aside.
[[nodiscard]] inline VersusPlacement openVersusPlacement() {
  return {.map = "",
          .host = {.x = 0, .z = -300},
          .guest = {.x = 0, .z = 300},
          .bystander = {.x = 0, .z = -4000}};
}

// What a finished battle left, besides the partner's state: for the result screen and the recycle
// shop.
struct BattleAftermath {
  // The stat raises as the partner took them (each stops at the care limits).
  game::partner::StatBlock statGains;
  // The stats before those raises: the end box counts up from them (battle_ui.c:
  // renderPostBattleStatsBox).
  game::partner::StatBlock statsBefore;
  // The moves learned that it did not know.
  std::vector<std::string> learnedMoves;
  // The items the beaten enemies left: item.c: spawnDroppedItems lays them on the ground where each
  // enemy stood once the end box closes, for the player to pick up.
  std::vector<game::battle::Drop> drops;
  // The stacks a defeat took (script_common.c: handleItemLoss).
  std::vector<game::inventory::Stack> itemsLost;
  // The resident that joined the city.
  std::optional<std::string> recruitJoined;
};

// Glues the battle system to the partner (apps/docs/reference/battle.md): builds the partner's
// fighter and condition from the session, starts the battle with the session's random numbers, and
// gives the result back: stats, care, time, lives, bits, drops and learned moves. It owns the
// partner's moves and saves them.
class BattleAdapter final : public SessionSystem {
public:
  explicit BattleAdapter(BattleAdapterDesc desc);
  ~BattleAdapter() override;
  BattleAdapter(const BattleAdapter&) = delete;
  BattleAdapter& operator=(const BattleAdapter&) = delete;
  BattleAdapter(BattleAdapter&&) = delete;
  BattleAdapter& operator=(BattleAdapter&&) = delete;

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  // Reads the battle and partner_moves sections and builds the move catalog. A read again writes
  // into the rules and the catalog already handed out, so a battle in progress and the field go on
  // pointing at valid ones and read the new values.
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  // The first partner's moves (partner_impl.c: initializePartner).
  core::Result<void> startNewGame(GameSession& session) override;
  // A reborn partner equips one move again (evolution.c: reincarnatePartner).
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;

  // The partner as a fighter: its species' row, stats, HP, MP and equipped moves.
  [[nodiscard]] core::Result<game::battle::Combatant>
  partnerCombatant(const GameSession& session) const;
  // This session's partner as a visitor to another game's world (the co-op guest's, for the host
  // to build its fighter from).
  [[nodiscard]] VisitingPartner visitorOf(const GameSession& session) const;
  // A visiting partner as a fighter: its species' row, its stats, HP, MP and equipped moves.
  [[nodiscard]] core::Result<game::battle::Combatant>
  visitingCombatant(const VisitingPartner& visitor) const;
  // Starts a battle with the partner (or the request's visitor), at the clock's minute, seeded from
  // the session's random numbers.
  core::Result<game::battle::Battle> start(GameSession& session, BattleRequest request);
  // A registered partner as a versus fighter (vs_scene.c: VS_loadFighterEntities): its species'
  // row, its record's stats at full HP and MP, its three techniques and its species' finisher
  // (VS_getFirstSpecialMove), with the normal charge mode, and its boosted technique when
  // `boosted` and it equips it. Fails on a species or a move this content does not have.
  [[nodiscard]] core::Result<game::battle::Combatant>
  versusCombatant(const game::versus::VersusFighter& fighter, bool boosted) const;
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
  void useOriginalRolls(std::optional<std::uint32_t> state) { originalRolls_ = state; }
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

  // Equips the species' move at `slot` in one of the four places, or empties it.
  core::Result<void> equip(const GameSession& session, std::size_t place,
                           std::optional<MoveSlot> slot);

  TechniqueToggle toggleTechnique(const GameSession& session, MoveSlot slot);
  [[nodiscard]] bool canFinishTechniqueEdit(const GameSession& session) const;

  // Teaches the partner a move outside battle (the gym's brains course: trn_reward.c:
  // TRN_tryLearnMove), with the moves learned along with it (utils2.c: learnMove). The ids it did
  // not know.
  std::vector<std::string> learnMove(std::string_view move);
  // A debug aid (the console's learn_all): the partner learns every move its species can learn
  // (learnableMoves), each as learnMove teaches it. The ids it did not know; none for a species
  // without a row.
  std::vector<std::string> learnAllMoves(const GameSession& session);

  [[nodiscard]] const PartnerMoves& moves() const { return moves_; }
  // The new form's moves after an evolution (evl.c: EVL_applyEvolution): it learns `learned` and
  // the moves learned with it (utils2.c: learnMove), and the four places become `equipped`.
  void
  evolveMoves(const std::optional<std::string>& learned,
              const std::array<std::optional<MoveSlot>, game::battle::EquippedSlots>& equipped);
  // A story order: the partner learns the move with this original number and the ones learned
  // with it (utils2.c: learnMove), and whether it knows one (story_orders_partner.cpp).
  core::Result<void> learnMoveNumber(std::int64_t number);
  [[nodiscard]] core::Result<bool> knowsMoveNumber(std::int64_t number) const;
  // The original numbers below ForgettableMoves of the moves the partner knows, from the lowest
  // (script_common.c: lostAllLives's pool, hasMove).
  [[nodiscard]] std::vector<std::int32_t> knownMoveNumbers() const;
  // utils2.c: unlearnMove: the partner forgets the move with this original number, and the first
  // of the four places that holds it empties. The ids it forgot (the original's 16-bit mask also
  // cleared the upper half of the move's word; dwe forgets only the move).
  std::vector<std::string> unlearnMoveNumber(const GameSession& session, std::int32_t number);
  [[nodiscard]] const game::battle::BattleRules& rules() const;
  // The species each variant borrows its effect points from (effect_common.c: getOriginalType),
  // once the rules are read; null before. It stays valid when the rules are read again.
  [[nodiscard]] const game::battle::EffectRules* effectRules() const {
    return rules_ ? &rules_->effects : nullptr;
  }
  // The tables the battles read, once the rules are read; null before.
  [[nodiscard]] const assets::DigimonTable* digimonTable() const {
    return desc_.digimon ? &*desc_.digimon : nullptr;
  }
  // The row a partner of a species fights with: its table row, or for one that lists no move (an
  // enemy's copy the developer's evolve made the partner) a copy with its stand-in's moves.
  [[nodiscard]] const assets::DigimonRow* partnerRow(std::string_view species) const {
    return rowOf(species);
  }
  [[nodiscard]] const assets::MoveTable* moveTable() const {
    return desc_.moves ? &*desc_.moves : nullptr;
  }
  [[nodiscard]] const game::battle::MoveCatalog& catalog() const;
  // The boosted techniques (the option boosted_techniques; apps/docs/modules/game/battle.md,
  // «Boosted techniques»): with them on, a partner that knows its species' boosted technique fights
  // with the catalog's boosted copy of it. Off until the game turns them on.
  void setBoostedMoves(bool on) { boostedOn_ = on; }
  [[nodiscard]] bool boostedMoves() const { return boostedOn_; }
  // The stance the partner starts a Folder battle in (the option battle_start_stance).
  void setStartStance(game::battle::Stance stance) { startStance_ = stance; }
  // The species' boosted technique, if the ruleset gives it one it can learn.
  [[nodiscard]] std::optional<std::string_view> boostedMoveOf(std::string_view species) const;

private:
  class Serializer;

  core::Result<void> loadTables(const ruleset::Ruleset& rules);
  [[nodiscard]] const assets::DigimonRow* rowOf(std::string_view species) const;
  void borrowMoves();
  // A partner of a species with a size patch fights with its body (radius, height) at that size.
  void scaleBody(game::battle::Combatant& fighter, std::string_view species) const;
  // Gives a partner of a species its boosted technique when the option is on and `known` (move
  // ids) holds it.
  void boost(game::battle::Combatant& fighter, std::string_view species,
             std::vector<std::string> known) const;
  [[nodiscard]] std::optional<MoveSlot> finisherSlot(const assets::DigimonRow& row) const;
  void giveRewards(GameSession& session, const game::battle::BattleResult& result,
                   BattleAftermath& aftermath) const;
  // A randomized run's drops: each enemy that drops an item drops its species' pick instead.
  void randomizeDrops(const GameSession& session,
                      std::vector<game::battle::Combatant>& enemies) const;

  BattleAdapterDesc desc_;
  std::optional<ruleset::Section> section_;
  std::unique_ptr<game::battle::BattleRules> rules_;
  std::unique_ptr<game::battle::MoveCatalog> catalog_;
  PartnerMoveRules moveRules_;
  // What a ruleset's species patches change for a partner of a species (the hidden content): the
  // type it fights with and its own versions of moves (move id -> the catalog's variant).
  std::map<std::string, game::battle::DigimonType, std::less<>> partnerTypes_;
  std::map<std::string, std::map<std::string, std::size_t, std::less<>>, std::less<>>
      partnerVariants_;
  // A partner species' size (its patch's field_scale): its body in battle (radius, height) as
  // drawn.
  std::map<std::string, float, std::less<>> partnerScales_;
  // Each species' boosted technique: its id and the catalog's boosted copy, made from the species'
  // own variant of it when it has one.
  std::map<std::string, std::pair<std::string, std::size_t>, std::less<>> boostedVariants_;
  bool boostedOn_ = false;
  game::battle::Stance startStance_ = game::battle::Stance::Aggressive;
  PartnerMoves moves_;
  // The rows of the species with a model and no move, with their stand-in's moves (borrowMoves).
  std::map<std::string, assets::DigimonRow, std::less<>> movesBorrowed_;
  std::unique_ptr<Serializer> serializer_;
  std::optional<std::uint32_t> originalRolls_;
};

} // namespace dwe::session
