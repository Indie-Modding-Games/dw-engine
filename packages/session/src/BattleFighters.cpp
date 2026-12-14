#include <BattleFighters.hpp>
#include <BattleMoveBook.hpp>
#include <BattleTables.hpp>
#include <GameSession.hpp>
#include <Partner.hpp>
#include <SessionMessages.hpp>
#include <SessionPerks.hpp>
#include <VersusProtocol.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace dwe::session {

namespace {

using game::partner::Stat;
using game::partner::StatBlock;
using messages::formatMessage;

// The widest stats a raised partner reaches, and so a registered one (partner care caps).
constexpr std::int32_t MaxPool = 9999;
constexpr std::int32_t MaxStat = 999;
constexpr std::int32_t MaxDiscipline = 100;

// A versus fighter's stats as another machine sent them: each within what a raised partner has.
core::Result<void> checkVersusStats(const game::versus::VersusFighter& fighter) {
  struct Range {
    std::string_view name;
    std::int32_t value;
    std::int32_t low;
    std::int32_t high;
  };
  const std::array ranges{Range{"hp", fighter.hp, 1, MaxPool},
                          Range{"mp", fighter.mp, 0, MaxPool},
                          Range{"offense", fighter.offense, 0, MaxStat},
                          Range{"defense", fighter.defense, 0, MaxStat},
                          Range{"speed", fighter.speed, 0, MaxStat},
                          Range{"brains", fighter.brains, 0, MaxStat},
                          Range{"discipline", fighter.discipline, 0, MaxDiscipline}};
  for (const Range& range : ranges) {
    if (range.value < range.low || range.value > range.high) {
      return core::fail(formatMessage(messages::VersusStatOutside, fighter.name, range.name,
                                      range.value, range.low, range.high));
    }
  }
  return {};
}

// The ids of the techniques a versus record equips.
std::vector<std::string> equippedOf(const game::versus::VersusFighter& fighter) {
  std::vector<std::string> equipped;
  for (const std::optional<std::string>& move : fighter.techniques) {
    if (move) {
      equipped.push_back(*move);
    }
  }
  return equipped;
}

} // namespace

void BattleFighters::boost(game::battle::Combatant& fighter, std::string_view species,
                           std::vector<std::string> known) const {
  if (boostedOn_ && tables_->ready()) {
    tables_->forms().boost(fighter, species, std::move(known), tables_->catalog());
  }
}

core::Result<game::battle::Combatant>
BattleFighters::partnerCombatant(const GameSession& session) const {
  auto fighter = visitingCombatant(visitorOf(session));
  if (fighter) {
    fighter->traits = session.partner().traits().effects;
    const ruleset::PerkKnobs perks = perksInForce(session);
    fighter->learnRollBonus = perks.learnRollBonus;
    fighter->wonBitsPercent = perks.battleBitsPercent;
  }
  return fighter;
}

VisitingPartner BattleFighters::visitorOf(const GameSession& session) const {
  const game::partner::PartnerState& state = session.partner().state();
  const PartnerMoves& moves = book_->moves();
  return {.species = state.species,
          .stats = state.stats.base,
          .hp = state.stats.currentHp,
          .mp = state.stats.currentMp,
          .chargeMode = state.stats.chargeMode,
          .equipped = moves.equipped,
          .condition = {.discipline = state.mood.discipline,
                        .tiredness = state.mood.tiredness,
                        .sick = state.conditions.has(game::partner::Condition::Sick),
                        .injured = state.conditions.has(game::partner::Condition::Injured),
                        .knownMoves = moves.learned},
          .startStance = startStance_};
}

core::Result<game::battle::Combatant>
BattleFighters::visitingCombatant(const VisitingPartner& partner) const {
  const assets::DigimonRow* row = tables_->species().rowOf(partner.species);
  if (row == nullptr) {
    return core::fail(formatMessage(messages::UnknownPartnerSpecies, partner.species));
  }
  game::battle::Combatant fighter = game::battle::combatantOf(*row);
  tables_->forms().dress(fighter, partner.species);
  fighter.traits = tables_->forms().traitsOf(partner.species, fighter.level);
  boost(fighter, partner.species, partner.condition.knownMoves);
  const StatBlock& base = partner.stats;
  fighter.stats = {.maxHp = base[Stat::Hp],
                   .maxMp = base[Stat::Mp],
                   .offense = base[Stat::Offense],
                   .defense = base[Stat::Defense],
                   .speed = base[Stat::Speed],
                   .brain = base[Stat::Brain]};
  fighter.hp = partner.hp;
  fighter.mp = partner.mp;
  // battle_setup.c: BTL_initializeCombat fights with the partner's own charge mode (0 unless a
  // mod changed it); the battle hands it back untouched, as BTL_deinitializeCombat restores it.
  fighter.chargeMode = game::battle::chargeModeOf(partner.chargeMode);
  // btl.c: a position the species has no move at is left empty (a visitor's slot past its row
  // too).
  for (std::size_t place = 0; place < partner.equipped.size(); ++place) {
    if (const std::optional<MoveSlot> slot = partner.equipped.at(place);
        slot && *slot >= 0 && std::cmp_less(*slot, row->moves.size())) {
      fighter.moves.at(place) = row->moves.at(static_cast<std::size_t>(*slot));
    }
  }
  return fighter;
}

core::Result<game::battle::Combatant>
BattleFighters::versusCombatant(const game::versus::VersusFighter& fighter, bool boosted) const {
  if (!tables_->ready()) {
    return core::fail(std::string{messages::BattleNotRead});
  }
  const game::battle::MoveCatalog& catalog = tables_->catalog();
  const assets::DigimonRow* row = tables_->species().rowOf(fighter.species);
  if (row == nullptr) {
    return core::fail(formatMessage(messages::VersusUnknownSpecies, fighter.name, fighter.species));
  }
  if (auto checked = checkVersusStats(fighter); !checked) {
    return std::unexpected{checked.error()};
  }
  game::battle::Combatant combatant = game::battle::combatantOf(*row);
  tables_->forms().dress(combatant, fighter.species);
  combatant.traits = tables_->forms().traitsOf(fighter.species, combatant.level);
  // vs_scene.c: VS_loadFighterEntities: the record's stats, full HP and MP, charge mode 0.
  combatant.stats = {.maxHp = fighter.hp,
                     .maxMp = fighter.mp,
                     .offense = fighter.offense,
                     .defense = fighter.defense,
                     .speed = fighter.speed,
                     .brain = fighter.brains};
  combatant.hp = fighter.hp;
  combatant.mp = fighter.mp;
  combatant.chargeMode = game::battle::ChargeMode::Normal;
  for (std::size_t place = 0; place < fighter.techniques.size(); ++place) {
    const std::optional<std::string>& move = fighter.techniques.at(place);
    if (move && !catalog.find(*move)) {
      return core::fail(formatMessage(messages::VersusUnknownMove, fighter.name, *move));
    }
    if (move) {
      combatant.moves.at(place) = move;
    }
  }
  if (boosted) {
    boost(combatant, fighter.species, equippedOf(fighter));
  }
  // moves[3] = VS_getFirstSpecialMove(species): the species' finisher, as a raised partner's.
  if (const std::optional<MoveSlot> slot = finisherSlot(*row, catalog)) {
    combatant.moves.at(game::battle::FinisherSlot) = row->moves.at(static_cast<std::size_t>(*slot));
  }
  return combatant;
}

} // namespace dwe::session
