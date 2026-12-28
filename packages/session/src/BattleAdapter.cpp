#include <BattleAdapter.hpp>
#include <BattleStrategies.hpp>
#include <BattleWildEvolution.hpp>
#include <GameHooks.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <Partner.hpp>
#include <PartnerEffects.hpp>
#include <PartnerEvents.hpp>
#include <SaveAutosave.hpp>
#include <SectionRules.hpp>
#include <SessionMessages.hpp>
#include <Specialties.hpp>
#include <VersusProtocol.hpp>
#include <WorldWeather.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

core::Result<ruleset::SpecialtyRules> readAddedSpecialties(const ruleset::Section& section) {
  return ruleset::readSpecialtyRules(section);
}

using game::battle::BattleResult;
using game::battle::Outcome;
using game::partner::StatBlock;
using game::save::AutosaveReason;

constexpr unsigned SeedHalfBits = 32;

// The names mods see for a battle's kind and outcome (game_hooks.hpp).
std::string_view battleKindName(game::battle::BattleKind kind) {
  switch (kind) {
  case game::battle::BattleKind::Normal:
    return "normal";
  case game::battle::BattleKind::Tournament:
    return "tournament";
  case game::battle::BattleKind::Arena:
    return "arena";
  case game::battle::BattleKind::Versus:
    return "versus";
  }
  return "normal";
}

std::string_view outcomeName(Outcome outcome) {
  switch (outcome) {
  case Outcome::Victory:
    return "victory";
  case Outcome::Fled:
    return "fled";
  case Outcome::Defeat:
    return "defeat";
  }
  return "defeat";
}

// The battle's stat raises, in the partner's order (both go HP, MP, offense, defense, speed,
// brain).
StatBlock statBlockOf(const game::battle::StatValues& gains) {
  StatBlock block;
  for (std::size_t index = 0; index < gains.size(); ++index) {
    block[game::partner::AllStats.at(index)] = gains.at(index);
  }
  return block;
}

game::partner::BattleResult partnerResultOf(Outcome outcome) {
  switch (outcome) {
  case Outcome::Victory:
    return game::partner::BattleResult::Won;
  case Outcome::Fled:
    return game::partner::BattleResult::Fled;
  case Outcome::Defeat:
    break;
  }
  return game::partner::BattleResult::Lost;
}

// A co-op partner's own end of the battle: running off is its flee, and being out of a lost one
// its defeat (docs/architecture/coop-combat.md §4.7, §4.8); otherwise the battle's outcome.
Outcome ownOutcomeOf(const BattleResult& result) {
  if (result.departure == game::battle::Departure::Fled) {
    return Outcome::Fled;
  }
  if (result.departure == game::battle::Departure::KnockedOut &&
      result.outcome != Outcome::Victory) {
    return Outcome::Defeat;
  }
  return result.outcome;
}

game::partner::BattleConsequences consequencesOf(const BattleResult& result) {
  return {.result = partnerResultOf(ownOutcomeOf(result)),
          .injured = result.injured,
          .mood = {.happiness = result.care.happiness,
                   .discipline = result.care.discipline,
                   .tiredness = result.care.tiredness},
          .battles = result.care.battles,
          .foodChange = result.foodChange,
          .livesLost = result.livesLost,
          .elapsedMinutes = result.elapsedMinutes,
          .hourCrossed = result.hourCrossed,
          .lifetimeHoursLost = result.lifetimeHoursLost};
}

// A fight the partner has alone takes no orders, and the orders' battle does nothing without them:
// it plays with the classic rules, where the partner decides.
game::battle::BattleSystemId systemOf(const GameSession& session, const BattleRequest& request) {
  if (request.tamerless) {
    return game::battle::BattleSystemId::Classic;
  }
  return game::battle::battleSystemOf(session.rules().battleSystem())
      .value_or(game::battle::BattleSystemId::Classic);
}

// The battle a request asks for, with the partner fighting and the session's clock and rules; the
// request's enemies, map and recruit move into it.
game::battle::BattleSetup setupOf(const GameSession& session, BattleRequest& request,
                                  game::battle::Combatant partner,
                                  const VisitingPartner& fighting) {
  return {.partner = std::move(partner),
          .condition = fighting.condition,
          .enemies = std::move(request.enemies),
          .scripted = request.scripted,
          .tamerless = request.tamerless,
          .map = std::move(request.map),
          .startMinute = session.clock().time().minute,
          .tamer = request.tamer,
          .kind = request.kind,
          .timeLimit = request.timeLimit,
          .recruitOnVictory = std::move(request.recruitOnVictory),
          .versus = std::nullopt,
          .allies = {},
          .system = systemOf(session, request),
          .startStance = fighting.startStance,
          .coopScaling = request.coopScaling,
          .learnChance = session.rules().randomizer().learnChance(),
          .noItems = request.noItems};
}

// A duel against another player's partner: the rival is the only enemy, with the classic rules.
core::Result<void> makeDuel(const BattleFighters& fighters, const BattleDuel& duel,
                            game::battle::BattleSetup& setup) {
  auto rival = fighters.visitingCombatant(duel.rival);
  if (!rival) {
    return std::unexpected{rival.error()};
  }
  rival->position = duel.position;
  setup.enemies.assign(1, std::move(*rival));
  setup.kind = game::battle::BattleKind::Versus;
  setup.versus =
      game::battle::VersusSetup{.rivalDiscipline = duel.rival.condition.discipline, .duel = true};
  setup.system = game::battle::BattleSystemId::Classic;
  setup.coopScaling = {};
  setup.learnChance = std::nullopt;
  setup.recruitOnVictory.reset();
  return {};
}

core::Result<void> addAllies(const GameSession& session, const BattleFighters& fighters,
                             const std::vector<BattleAlly>& allies,
                             game::battle::BattleSetup& setup) {
  for (const BattleAlly& ally : allies) {
    const VisitingPartner joining = ally.visitor ? *ally.visitor : fighters.visitorOf(session);
    auto fighter = fighters.visitingCombatant(joining);
    if (!fighter) {
      return std::unexpected{fighter.error()};
    }
    fighter->position = ally.partner;
    setup.allies.push_back({.partner = std::move(*fighter),
                            .condition = joining.condition,
                            .tamer = ally.tamer,
                            .owner = ally.owner,
                            .startStance = joining.startStance});
  }
  return {};
}

// A wild battle a wild evolution may happen in: a plain field fight of this session's own partner,
// none of the story's, the tournaments', a duel's or co-op's.
bool wildFight(const BattleRequest& request) {
  return request.kind == game::battle::BattleKind::Normal && !request.scripted &&
         !request.predefined && !request.tamerless && !request.timeLimit && !request.duel &&
         !request.visitor && request.allies.empty();
}

// A battle the field's weather reaches: a fight on the map, none of the tournaments' or a duel.
bool fieldFight(const BattleRequest& request) {
  return request.kind == game::battle::BattleKind::Normal && !request.timeLimit && !request.duel;
}

// The weather's changes by specialty: the base ones and the ruleset's added ones, by number.
game::battle::BattleWeather battleWeatherOf(const WorldWeather& weather,
                                            const game::battle::BattleRules& rules,
                                            game::weather::WeatherKind kind) {
  if (kind == game::weather::WeatherKind::None) {
    return {};
  }
  std::vector<std::string> names{game::weather::BaseSpecialtyNames.begin(),
                                 game::weather::BaseSpecialtyNames.end()};
  for (const ruleset::AddedSpecialty& added : rules.affinity.added) {
    names.push_back(added.id);
  }
  return {.kind = std::string{game::weather::weatherKindName(kind)},
          .specialtyPercent = game::weather::specialtyPercents(weather.rules(), kind, names)};
}

// What each enemy may evolve into (game::battle::wildFormOf): a target of the rules a stage above
// it and at most one past the partner's.
std::vector<std::optional<game::battle::Combatant>>
wildFormsOf(const BattleTables& tables, const game::battle::BattleSetup& setup) {
  const game::battle::BattleRules& rules = tables.rules();
  const game::battle::WildEvolutionRules& wild = rules.extras.wildEvolution;
  std::vector<std::optional<game::battle::Combatant>> forms;
  for (const game::battle::Combatant& enemy : setup.enemies) {
    std::optional<game::battle::Combatant> form;
    const auto target = wild.targets.find(enemy.species);
    const assets::DigimonRow* row =
        target != wild.targets.end() ? tables.species().rowOf(target->second.species) : nullptr;
    if (row != nullptr && row->level <= setup.partner.level + 1) {
      form = game::battle::wildFormOf(enemy, *row, target->second, tables.catalog(),
                                      game::battle::wildStatPercent(wild, row->level),
                                      rules.limits.statCap);
    }
    forms.push_back(std::move(form));
  }
  if (std::ranges::none_of(forms, [](const auto& form) { return form.has_value(); })) {
    forms.clear();
  }
  return forms;
}

std::uint64_t seedFrom(ruleset::Random& random) {
  const std::uint64_t high = random.next();
  return (high << SeedHalfBits) | random.next();
}

// The randomizer's drops (its option drops): each enemy that drops an item drops one of the pool,
// another one every battle.
void randomizeDrops(GameSession& session, const InventoryAdapter* inventory,
                    std::vector<game::battle::Combatant>& enemies) {
  const game::randomizer::Randomizer& randomizer = session.rules().randomizer();
  if (!randomizer.settings().drops || inventory == nullptr) {
    return;
  }
  const std::vector<std::string> pool = inventory->parts().bag.randomItems(randomizer);
  for (game::battle::Combatant& enemy : enemies) {
    if (!enemy.dropItem) {
      continue;
    }
    if (auto drop = randomizer.drop(*enemy.dropItem, seedFrom(session.random()), pool)) {
      enemy.dropItem = std::move(*drop);
    }
  }
}

// The bits to the bag, and what a defeat takes from it.
void giveRewards(GameSession& session, InventoryAdapter* inventory, const BattleResult& result,
                 BattleAftermath& aftermath) {
  aftermath.drops = result.drops;
  if (inventory == nullptr) {
    return;
  }
  inventory->inventory().addMoney(result.bits);
  // A lost tournament match takes nothing (std_main.c: STD_deinitializeCombat).
  if (result.outcome == Outcome::Defeat && result.kind != game::battle::BattleKind::Tournament) {
    aftermath.itemsLost = inventory->loseOnDefeat(session);
  }
}

// One battle of a versus series (VS_DISCIPLINE[0] and [1]: each side obeys with its own record's
// discipline).
game::battle::BattleSetup versusSetupOf(const game::versus::VersusFighter& host,
                                        const game::versus::VersusFighter& guest,
                                        const VersusPlacement& placement,
                                        game::battle::Combatant first,
                                        game::battle::Combatant second, std::int32_t timeLimit) {
  std::vector<game::battle::Combatant> enemies;
  enemies.push_back(std::move(second));
  return {.partner = std::move(first),
          .condition = {.discipline = host.discipline,
                        .tiredness = 0,
                        .sick = false,
                        .injured = false,
                        .knownMoves = {}},
          .enemies = std::move(enemies),
          .scripted = true,
          .tamerless = false,
          .map = placement.map,
          .startMinute = 0,
          .tamer = placement.bystander,
          .kind = game::battle::BattleKind::Versus,
          .timeLimit = timeLimit,
          .recruitOnVictory = std::nullopt,
          .versus = game::battle::VersusSetup{.rivalDiscipline = guest.discipline},
          .allies = {},
          .system = game::battle::BattleSystemId::Classic,
          .coopScaling = {}};
}

} // namespace

BattleAdapter::BattleAdapter(BattleAdapterDesc desc)
    : inventory_(desc.inventory),
      tables_(desc.files, std::move(desc.digimon), std::move(desc.moves)), book_(tables_),
      fighters_(tables_, book_) {}

ruleset::SectionChecks BattleAdapter::sectionChecks() const {
  return {{std::string{game::battle::SectionName}, game::battle::checkBattleSection},
          {std::string{PartnerMovesSection}, checkWith(readPartnerMoveRules)},
          {std::string{game::battle::ExtrasSectionName}, game::battle::checkBattleExtrasSection},
          {std::string{ruleset::SpecialtiesSection}, checkWith(readAddedSpecialties)}};
}

core::Result<void> BattleAdapter::readRules(const ruleset::Ruleset& rules) {
  return tables_.read(rules);
}

core::Result<void> BattleAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{MovesSaveName}, book_, game::save::MigrationChain{});
}

core::Result<void> BattleAdapter::startNewGame(GameSession& session) {
  return book_.startNewGame(session);
}

void BattleAdapter::routePartnerEvent(GameSession& /*session*/,
                                      const game::partner::PartnerEvent& event) {
  if (event.kind == game::partner::EventKind::Reborn) {
    book_.reborn();
  }
}

core::Result<game::battle::Battle> BattleAdapter::start(GameSession& session,
                                                        BattleRequest request) {
  if (!tables_.ready()) {
    return core::fail(std::string{messages::BattleNotRead});
  }
  if (start_.adjust) {
    start_.adjust(session, request);
  }
  const VisitingPartner fighting =
      request.visitor ? *request.visitor : fighters_.visitorOf(session);
  auto partner = fighters_.visitingCombatant(fighting);
  if (!partner) {
    return std::unexpected{partner.error()};
  }
  // The own partner fights with the traits of its life; a visitor and a duel keep its species'.
  if (!request.visitor && !request.duel) {
    partner->traits = session.partner().traits().effects;
  }
  partner->position = request.partner;
  auto strategies = game::battle::createStrategies(tables_.section());
  if (!strategies) {
    return std::unexpected{strategies.error()};
  }
  // What mods hear once the battle started (battle.started), taken before the request moves.
  const std::string firstEnemy =
      request.enemies.empty() ? std::string{} : request.enemies[0].species;
  const std::string map = request.map;
  const BattleStartedEvent started{.kind = battleKindName(request.kind),
                                   .map = map,
                                   .enemies = static_cast<std::int64_t>(request.enemies.size()),
                                   .firstEnemy = firstEnemy,
                                   .scripted = request.scripted};
  game::battle::BattleSetup setup = setupOf(session, request, std::move(*partner), fighting);
  if (request.duel) {
    if (auto dueled = makeDuel(fighters_, *request.duel, setup); !dueled) {
      return std::unexpected{dueled.error()};
    }
  } else {
    randomizeDrops(session, inventory_, setup.enemies);
  }
  if (auto joined = addAllies(session, fighters_, request.allies, setup); !joined) {
    return std::unexpected{joined.error()};
  }
  if (fighters_.wildEvolution() && tables_.rules().extras.wildEvolution.on && wildFight(request)) {
    setup.wildForms = wildFormsOf(tables_, setup);
  }
  if (start_.weather != nullptr && fieldFight(request)) {
    setup.weather =
        battleWeatherOf(*start_.weather, tables_.rules(), start_.weather->kindOn(session, map));
  }
  setup.bitsMultiplier = fighters_.bitsMultiplier();
  auto battle = game::battle::Battle::start(std::move(setup), tables_.rules(), tables_.catalog(),
                                            std::move(*strategies), seedFrom(session.random()));
  if (battle && start_.originalRolls) {
    battle->useOriginalRolls(*start_.originalRolls);
  }
  if (battle && !request.duel) {
    session.hooks().battleStarted(started);
  }
  return battle;
}

core::Result<game::battle::Battle> BattleAdapter::startVersus(
    const game::versus::VersusFighter& host, const game::versus::VersusFighter& guest,
    const VersusPlacement& placement, std::uint64_t seed, bool boosted) const {
  if (!tables_.ready()) {
    return core::fail(std::string{messages::BattleNotRead});
  }
  const game::battle::BattleRules& rules = tables_.rules();
  if (!rules.versus) {
    return core::fail(std::string{messages::VersusNotRead});
  }
  auto first = fighters_.versusCombatant(host, boosted);
  if (!first) {
    return std::unexpected{first.error()};
  }
  auto second = fighters_.versusCombatant(guest, boosted);
  if (!second) {
    return std::unexpected{second.error()};
  }
  first->position = placement.host;
  second->position = placement.guest;
  auto strategies = game::battle::createStrategies(tables_.section());
  if (!strategies) {
    return std::unexpected{strategies.error()};
  }
  return game::battle::Battle::start(versusSetupOf(host, guest, placement, std::move(*first),
                                                   std::move(*second),
                                                   rules.versus->timeLimitSeconds),
                                     rules, tables_.catalog(), std::move(*strategies), seed);
}

core::Result<BattleAftermath> BattleAdapter::finish(GameSession& session,
                                                    const BattleResult& result) {
  if (!tables_.ready()) {
    return core::fail(std::string{messages::BattleNotRead});
  }
  game::partner::Partner& partner = session.partner();
  BattleAftermath aftermath;
  // battle_ui.c: battleStatsGainsAndDrops: the HP and MP it ends with, then the raises.
  game::partner::PartnerStats stats = partner.state().stats;
  stats.currentHp = result.partnerHp;
  stats.currentMp = result.partnerMp;
  partner.growth().setStats(stats);
  aftermath.statsBefore = stats.base;
  aftermath.statGains = partner.growth().addStatGains(statBlockOf(result.statGains));
  partner.activities().applyBattle(consequencesOf(result), session.clock());
  for (const std::string& move : result.learnedMoves) {
    if (learn(book_.moves(), move)) {
      aftermath.learnedMoves.push_back(move);
    }
  }
  giveRewards(session, inventory_, result, aftermath);
  aftermath.recruitJoined = result.recruitJoined;
  session.autosave().requestAutosave(AutosaveReason::BattleEnd);
  if (aftermath.recruitJoined) {
    session.autosave().requestAutosave(AutosaveReason::RecruitJoin);
  }
  if (result.kind != game::battle::BattleKind::Normal) {
    session.autosave().requestAutosave(AutosaveReason::TournamentResult);
  }
  session.hooks().battleEnded({.kind = battleKindName(result.kind),
                               .outcome = outcomeName(result.outcome),
                               .recruit = aftermath.recruitJoined.value_or(std::string{})});
  session.care().afterCommand();
  return aftermath;
}

core::Result<BattleAftermath> BattleAdapter::finishVisitor(GameSession& session,
                                                           const BattleResult& result) {
  if (!tables_.ready()) {
    return core::fail(std::string{messages::BattleNotRead});
  }
  BattleAftermath aftermath;
  aftermath.drops = result.drops;
  if (inventory_ != nullptr) {
    inventory_->inventory().addMoney(result.bits);
  }
  session.autosave().requestAutosave(AutosaveReason::BattleEnd);
  session.hooks().battleEnded(
      {.kind = battleKindName(result.kind), .outcome = outcomeName(result.outcome), .recruit = {}});
  session.care().afterCommand();
  return aftermath;
}

} // namespace dwe::session
