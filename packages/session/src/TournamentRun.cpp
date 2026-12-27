#include <BattleAdapter.hpp>
#include <CollectionRecord.hpp>
#include <CollectionsCupEntry.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <StoryAdapter.hpp>
#include <TournamentLookups.hpp>
#include <TournamentRun.hpp>
#include <TournamentTables.hpp>

#include <algorithm>
#include <format>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

// script_value.c: enforceStatsLimits.
std::int32_t capped(std::int64_t value, std::int32_t limit) {
  return static_cast<std::int32_t>(std::clamp<std::int64_t>(value, 0, limit));
}

// The level and the move slots of the rival's species.
game::tournament::RivalSpecies rivalSpecies(const assets::DigimonRow& row,
                                            const assets::MoveTable& moves) {
  game::tournament::RivalSpecies species{.level = row.level, .moves = {}};
  for (std::size_t slot = 0; slot < row.moves.size(); ++slot) {
    if (const std::optional<std::string>& id = row.moves.at(slot)) {
      if (const assets::MoveEntry* move = moves.find(*id)) {
        species.moves.at(slot) = game::tournament::SlotMove{.number = move->index,
                                                            .mpCost = move->mpCost,
                                                            .range = move->range,
                                                            .finisher = move->added.finisher};
      }
    }
  }
  return species;
}

// The rival made for the cup as a fighter standing at `rival`.
game::battle::Combatant rivalCombatant(const assets::DigimonRow& row,
                                       const game::tournament::Rival& made,
                                       const game::tournament::TournamentRules& rules,
                                       game::battle::Point rival) {
  game::battle::Combatant enemy = game::battle::combatantOf(row);
  enemy.stats = {.maxHp = made.hp,
                 .maxMp = made.mp,
                 .offense = made.offense,
                 .defense = made.defense,
                 .speed = made.speed,
                 .brain = made.brain};
  enemy.hp = made.hp;
  enemy.mp = made.mp;
  // The rival's four places keep the original's order: three techniques and, in the fourth, the
  // finisher, which enters the battle's finisher slot.
  for (std::size_t place = 0; place < made.slots.size(); ++place) {
    if (const std::optional<std::size_t> slot = made.slots.at(place)) {
      enemy.moves.at(place == 3 ? game::battle::FinisherSlot : place) = row.moves.at(*slot);
    }
  }
  // The rules' priorities keep the original's four places: the fourth is the finisher's, which
  // enters the fifth slot.
  for (std::size_t place = 0; place < rules.moves.priorities.size(); ++place) {
    enemy.movePriorities.at(place == 3 ? game::battle::FinisherSlot : place) =
        rules.moves.priorities.at(place);
  }
  enemy.focusesPartner = true;
  enemy.position = rival;
  return enemy;
}

// Gives a won cup's extra prizes.
void giveExtraPrizes(InventoryAdapter* inventory,
                     const std::vector<game::tournament::ExtraPrize>& prizes, std::int32_t cup) {
  if (prizes.empty()) {
    return;
  }
  if (inventory == nullptr) {
    core::logWarning("[port:tournament] extra prizes of cup {}: the game has no bag", cup);
    return;
  }
  game::inventory::Inventory& bag = inventory->inventory();
  for (const game::tournament::ExtraPrize& prize : prizes) {
    if (prize.money != 0) {
      bag.addMoney(prize.money);
    }
    if (!prize.item) {
      continue;
    }
    const assets::ItemEntry* entry = inventory->items().findByOriginalIndex(*prize.item);
    if (entry == nullptr) {
      core::logWarning("[port:tournament] extra prize of cup {}: no item {}", cup, *prize.item);
      continue;
    }
    const game::inventory::AddResult added =
        bag.add(inventory->items().handleOf(*entry), prize.amount);
    core::logInfo("[port:tournament] extra prize of cup {}: item {} x{} (added {})", cup,
                  *prize.item, prize.amount, added.added);
  }
}

struct CupToDraw {
  TournamentEntry entry;
  game::tournament::CupData data;
  bool wholeList = false;
};

core::Result<CupToDraw> baseCupToDraw(const TournamentAdapterDesc& desc,
                                      const game::tournament::TournamentRules& rules) {
  auto cup = desc.story->state().variable(rules.cupVariable);
  if (!cup) {
    return std::unexpected{cup.error()};
  }
  auto listing = tournamentMapListing(*desc.files, desc.story);
  if (!listing) {
    return std::unexpected{listing.error()};
  }
  auto data = game::tournament::cupDataOf(listing->second, *cup);
  if (!data) {
    return std::unexpected{data.error()};
  }
  return CupToDraw{.entry = {.cup = *cup, .strength = *cup, .added = nullptr},
                   .data = std::move(*data),
                   .wholeList = false};
}

core::Result<CupToDraw> addedCupToDraw(const TournamentAdapterDesc& desc,
                                       const TournamentTables& tables, std::string_view cup) {
  const auto cups = tables.cups();
  const auto found = std::ranges::find(cups, cup, &game::collections::CupDefinition::id);
  if (found == cups.end() || !found->added) {
    return core::fail(std::format("no pack cup {}", cup));
  }
  CupToDraw drawn{.entry = {.cup = found->index,
                            .strength = game::collections::strengthCupOf(cups, *found),
                            .added = &*found},
                  .data = {},
                  .wholeList = true};
  for (const std::string& rival : found->rivals) {
    if (const assets::DigimonRow* row = tournamentRowOfId(desc.battle, rival)) {
      drawn.data.rivals.push_back(row->index);
    } else {
      core::logWarning("[collections] cup {}: no rival species {}", found->id, rival);
    }
  }
  return drawn;
}

} // namespace

core::Result<void> TournamentRun::begin(GameSession& session, std::string_view addedCup) {
  bracket_.reset();
  entry_ = {};
  const game::tournament::TournamentRules* rules = tables_->rules();
  if (rules == nullptr || desc_.story == nullptr || !tournamentSpeciesReady(desc_.battle)) {
    return core::fail("there are no tournament rules");
  }
  auto toDraw =
      addedCup.empty() ? baseCupToDraw(desc_, *rules) : addedCupToDraw(desc_, *tables_, addedCup);
  if (!toDraw) {
    return std::unexpected{toDraw.error()};
  }
  game::story::StoryState& story = desc_.story->state();
  auto partner = knownTournamentPartnerRow(*desc_.battle, session);
  if (!partner) {
    return std::unexpected{partner.error()};
  }
  const auto resident = [&](std::int32_t species) {
    if (toDraw->wholeList && !toDraw->data.rivals.empty()) {
      return true;
    }
    const auto set = story.trigger(rules->recruitTriggerBase + species);
    return set && *set;
  };
  ruleset::Random& random = session.random();
  auto rivals = game::tournament::drawRivals(*rules, toDraw->entry.cup, toDraw->data, resident,
                                             (*partner)->index, random);
  if (!rivals) {
    return std::unexpected{rivals.error()};
  }
  const auto level = [this](std::int32_t species) {
    const assets::DigimonRow* row = tournamentRowOfNumber(desc_.battle, species);
    return row != nullptr ? row->level : 0;
  };
  bracket_ = game::tournament::drawBracket(*rules, *rivals, (*partner)->index, level, random);
  entry_ = toDraw->entry;
  round_ = 0;
  wins_ = 0;
  lost_ = false;
  core::logInfo("[port:tournament] startTournament (utils2.c:577): cup {} in slot {}, rivals "
                "{}, {} and {}",
                entry_.cup, bracket_->playerSlot, bracket_->opponents[0], bracket_->opponents[1],
                bracket_->opponents[2]);
  if (entry_.added != nullptr) {
    core::logInfo("[collections] cup {} entered at the counter, as strong as cup {}",
                  entry_.added->id, entry_.strength);
  }
  return {};
}

std::string_view TournamentRun::arenaModel() const {
  return entry_.added != nullptr ? std::string_view{entry_.added->arena} : std::string_view{};
}

std::string TournamentRun::cardImage() const {
  if (entry_.added != nullptr && !entry_.added->banner.empty()) {
    return entry_.added->banner;
  }
  return tables_->arenas().cardImage(entry_.strength);
}

core::Result<BattleRequest> TournamentRun::matchRequest(GameSession& session,
                                                        game::battle::Point partner,
                                                        game::battle::Point tamer, std::string map,
                                                        game::battle::Point rival) {
  const game::tournament::TournamentRules* rules = tables_->rules();
  if (rules == nullptr || !bracket_ || round_ >= game::tournament::Rounds || lost_) {
    return core::fail("no tournament match is due");
  }
  const std::int32_t number = bracket_->opponents.at(round_);
  const assets::DigimonRow* row = tournamentRowOfNumber(desc_.battle, number);
  const assets::MoveTable* moves = desc_.battle->tables().moveTable();
  if (row == nullptr || moves == nullptr) {
    return core::fail(std::format("the rival species {} is unknown", number));
  }
  ruleset::Random& random = session.random();
  const game::tournament::Rival made =
      game::tournament::makeRival(*rules, entry_.strength, rivalSpecies(*row, *moves), random);
  BattleRequest request;
  request.enemies.push_back(rivalCombatant(*row, made, *rules, rival));
  request.scripted = true;
  request.matchMusic = tables_->arenas().matchMusicOf(map, arenaModel());
  request.map = std::move(map);
  request.tamer = tamer;
  request.partner = partner;
  request.kind = game::battle::BattleKind::Tournament;
  request.timeLimit = rules->timeLimit;
  return request;
}

bool TournamentRun::matchOver(GameSession& session, game::battle::Outcome outcome) {
  const game::tournament::TournamentRules* rules = tables_->rules();
  if (rules == nullptr || !bracket_) {
    return false;
  }
  // STD_deinitializeCombat: a fifth of the maximums back, whatever the outcome.
  game::partner::Partner& partner = session.partner();
  game::partner::PartnerStats stats = partner.state().stats;
  const std::int32_t maxHp = stats.base[game::partner::Stat::Hp];
  const std::int32_t maxMp = stats.base[game::partner::Stat::Mp];
  stats.currentHp =
      std::min(std::max(stats.currentHp, 0) + (maxHp / rules->recoveryDivisor), maxHp);
  stats.currentMp =
      std::min(std::max(stats.currentMp, 0) + (maxMp / rules->recoveryDivisor), maxMp);
  partner.growth().setStats(stats);
  ++round_;
  if (outcome == game::battle::Outcome::Victory) {
    ++wins_;
  } else {
    lost_ = true;
  }
  core::logInfo("[port:tournament] STD_tournamentMain (std_setup.c:561): round {} {}", round_,
                outcome == game::battle::Outcome::Victory ? "won" : "lost");
  return !lost_ && round_ < game::tournament::Rounds;
}

namespace {

// A base cup won is its story trigger, as in the original; one with no trigger of its own is kept
// by id too.
core::Result<void> markCupWon(game::story::StoryState& story,
                              const game::tournament::TournamentRules& rules,
                              const TournamentTables& tables, CollectionRecord* record,
                              std::int32_t cup) {
  const auto& cups = tables.cups();
  const auto known = std::ranges::find(cups, cup, &game::collections::CupDefinition::index);
  if (known != cups.end() && record != nullptr && !tables.wonTrigger(*known)) {
    record->markCupWon(known->id);
    if (known->added) {
      return {};
    }
  }
  return story.setTrigger(rules.wonTriggerBase + cup, true);
}

} // namespace

core::Result<std::int32_t> TournamentRun::finish(GameSession& session) {
  if (tables_->rules() == nullptr || !bracket_) {
    return core::fail("no tournament runs");
  }
  const game::tournament::TournamentRules& rules = *tables_->rules();
  const TournamentRecordLimits& limits = tables_->limits();
  game::story::StoryState& story = desc_.story->state();
  const bool added = entry_.added != nullptr;
  if (!added) {
    if (auto cleared = story.setTrigger(rules.registeredTrigger, false); !cleared) {
      return std::unexpected{cleared.error()};
    }
  }
  TamerRecord record = session.progress().tamer().record;
  if (wins_ == game::tournament::winsNeeded(rules, entry_.strength)) {
    record.tournamentsWon = capped(std::int64_t{record.tournamentsWon} + 1, limits.won);
    if (auto won = markCupWon(story, rules, *tables_, desc_.record, entry_.cup); !won) {
      return std::unexpected{won.error()};
    }
    giveExtraPrizes(desc_.inventory, tables_->extraPrizes(entry_.cup), entry_.cup);
  } else {
    ++record.tournamentsLost;
  }
  record.tournamentWins = capped(std::int64_t{record.tournamentWins} + wins_, limits.wins);
  record.tournamentsLost = capped(record.tournamentsLost, limits.lost);
  session.progress().setTamerRecord(record);
  if (!added) {
    if (auto written = story.setVariable(rules.resultVariable, static_cast<std::uint8_t>(wins_));
        !written) {
      return std::unexpected{written.error()};
    }
  }
  core::logInfo("[port:tournament] startTournament (utils2.c:671): cup {} over with {} wins",
                entry_.cup, wins_);
  bracket_.reset();
  entry_.added = nullptr;
  return wins_;
}

} // namespace dwe::session
