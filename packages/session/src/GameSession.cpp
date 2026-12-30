#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <SessionActivities.hpp>
#include <SessionMessages.hpp>
#include <SessionPerks.hpp>

#include <memory>
#include <utility>

namespace dwe::session {

namespace {

using messages::formatMessage;

// The checks of every section the session's systems read.
ruleset::SectionChecks allChecks(const std::vector<std::unique_ptr<SessionSystem>>& systems) {
  ruleset::SectionChecks checks = game::partner::partnerSectionChecks();
  checks.insert_or_assign(std::string{game::save::SaveSectionName}, game::save::saveSectionCheck());
  for (auto& [name, check] : sessionSectionChecks()) {
    checks.insert_or_assign(name, std::move(check));
  }
  for (auto& [name, check] : game::randomizer::randomizerSectionChecks()) {
    checks.insert_or_assign(name, std::move(check));
  }
  for (const std::unique_ptr<SessionSystem>& system : systems) {
    for (auto& [name, check] : system->sectionChecks()) {
      checks.insert_or_assign(name, std::move(check));
    }
  }
  return checks;
}

core::Result<ruleset::RulesetStore> loadStore(SessionDesc& desc) {
  ruleset::SectionChecks checks = allChecks(desc.systems);
  if (desc.rules) {
    return ruleset::RulesetStore::adopt(*desc.files, std::move(*desc.rules), std::move(checks));
  }
  return ruleset::RulesetStore::load(*desc.files, desc.rulesetId, std::move(checks));
}

core::Result<std::shared_ptr<const game::partner::SpeciesTable>>
speciesOf(const SessionDesc& desc, const ruleset::Ruleset& rules) {
  if (desc.species) {
    return desc.species;
  }
  auto species = game::partner::loadSpeciesTable(*desc.files, rules);
  if (!species) {
    return core::fail(formatMessage(messages::SpeciesFailed, species.error().message));
  }
  return std::make_shared<const game::partner::SpeciesTable>(std::move(*species));
}

// The species, the new game's stats and the playthrough's state, from the current ruleset.
core::Result<void> makeState(SessionParts& parts) {
  const ruleset::Ruleset& current = parts.rules->store().current();
  auto species = speciesOf(parts.desc, current);
  if (!species) {
    return std::unexpected{species.error()};
  }
  parts.species = std::move(*species);
  if (parts.desc.files != nullptr) {
    auto starting = assets::loadNewGameStats(*parts.desc.files);
    if (!starting) {
      return core::fail(formatMessage(messages::NewGameStatsFailed, starting.error().message));
    }
    parts.newGameStats = std::move(*starting);
  }
  auto stateRules = readStateRules(current);
  if (!stateRules) {
    return std::unexpected{stateRules.error()};
  }
  parts.state = std::make_unique<SessionState>(stateRules->clock, std::move(stateRules->partner),
                                               *parts.species, parts.desc.seed);
  return {};
}

core::Result<void> setUp(SessionParts& parts) {
  if (auto made = makeState(parts); !made) {
    return made;
  }
  parts.saves = std::make_unique<SessionSaves>(parts);
  if (auto read = parts.rules->read(); !read) {
    return read;
  }
  return parts.saves->open();
}

game::partner::PartnerStats startingStats(const SessionParts& parts, const NewGameRules& start) {
  using game::partner::Stat;
  if (!parts.newGameStats) {
    // No extracted data: the ruleset's own stats, with HP and MP full.
    return {.base = start.stats,
            .currentHp = start.stats[Stat::Hp],
            .currentMp = start.stats[Stat::Mp]};
  }
  // What the new-game script sets (dg 193: SET_STAT for the partner's type, or the other run).
  const assets::StartingStats& set = parts.newGameStats->statsOf(start.partner);
  game::partner::PartnerStats stats{.base = {}, .currentHp = set.hp, .currentMp = set.mp};
  stats.base[Stat::Hp] = set.maxHp;
  stats.base[Stat::Mp] = set.maxMp;
  stats.base[Stat::Offense] = set.offense;
  stats.base[Stat::Defense] = set.defense;
  stats.base[Stat::Speed] = set.speed;
  stats.base[Stat::Brain] = set.brains;
  return stats;
}

// The new game's rules with the partner the opening or the randomizer picked.
NewGameRules newGameStart(SessionParts& parts, const NewGameChoice& choice) {
  SessionState& state = *parts.state;
  NewGameRules start = state.rules.newGame;
  if (!choice.partner.empty()) {
    // main.c: main raises 3 or 0x11 as the opening's answer picked (readPStat(0xFE)).
    core::logDebug("[port:story] main (main.c:3445): the opening picked partner {}",
                   choice.partner);
    start.partner = choice.partner;
  }
  state.randomizer.setSettings(parts.desc.randomizer);
  if (auto starter = state.randomizer.starter(start.partner, parts.rules->rookies())) {
    core::logInfo("{}", formatMessage(messages::RandomStarter, start.partner, *starter));
    start.partner = std::move(*starter);
  }
  return start;
}

// A new clock at the ruleset's start, at the speed and running state the old one had.
void restartClock(ruleset::GameClock& clock) {
  const double speed = clock.speed();
  const bool running = clock.running();
  clock = ruleset::GameClock{clock.rules()};
  clock.setSpeed(speed);
  clock.setRunning(running);
}

void resetPlaythrough(SessionParts& parts, const NewGameRules& start, const NewGameChoice& choice) {
  SessionState& state = *parts.state;
  state.tamer = {.level = start.tamerLevel, .look = choice.look};
  state.savedPlace.reset();
  state.ending.cleared = false;
  state.ending.map.reset();
  state.mode.id = parts.desc.modeId;
  state.mode.ownOptions.clear();
  state.mode.battle = parts.desc.battle;
  parts.saves->startPlaythrough();
  parts.progress->restart({.tamer = choice.tamerName, .partner = choice.partnerName}, 0.0);
  parts.care->forgetEvents();
}

// The partner lives the clock's step, but not what it lived ahead of the world (a course's hour,
// or a guest's own night before it went back to the world's time), and the systems tick.
void liveClockStep(SessionParts& parts, const ClockStep& step) {
  SessionState& state = *parts.state;
  // clock.c: tickGameClock ends with updateBGM while game time runs.
  if (step.timeRuns) {
    parts.audio->updateBgm();
  }
  SessionPartnerLead& lead = parts.world->lead();
  const ruleset::ClockAdvance care = lead.unlived(step.advance);
  if (parts.world->clockShare() != ClockShare::Own) {
    lead.startSkippedDays(step.advance, care);
  }
  state.partner.tick(state.clock, care, parts.field->careContext());
  const ruleset::ClockAdvance crossed = joined(step.stood, care);
  for (const std::unique_ptr<SessionSystem>& system : parts.desc.systems) {
    system->tick(*parts.owner, crossed);
  }
  parts.perks->tick(step.advance);
}

} // namespace

core::Result<std::unique_ptr<GameSession>> GameSession::create(SessionDesc desc) {
  if (desc.files == nullptr) {
    return core::fail(std::string{messages::NoFiles});
  }
  const std::string rulesetId = desc.rules ? desc.rules->id() : desc.rulesetId;
  auto store = loadStore(desc);
  if (!store) {
    return core::fail(formatMessage(messages::RulesetFailed, rulesetId, store.error().message));
  }
  std::unique_ptr<GameSession> session{new GameSession{std::move(desc), std::move(*store)}};
  if (auto ready = setUp(*session->parts_); !ready) {
    return std::unexpected{ready.error()};
  }
  return session;
}

GameSession::GameSession(SessionDesc desc, ruleset::RulesetStore store)
    : parts_(new SessionParts{*this, std::move(desc), std::move(store)}) {}

core::Result<void> GameSession::startNewGame(const NewGameChoice& choice) {
  SessionParts& parts = *parts_;
  SessionState& state = *parts.state;
  const NewGameRules start = newGameStart(parts, choice);
  restartClock(state.clock);
  const game::partner::PartnerStats stats = startingStats(parts, start);
  if (parts.species->find(start.partner) == nullptr) {
    return core::fail(formatMessage(messages::UnknownStartSpecies, start.partner));
  }
  // The same seed starts the same playthrough, whatever came before in this session.
  const std::uint64_t seed = parts.desc.seed;
  state.partner.random().restoreState(ruleset::Random{seed}.state());
  state.random.reseed(seed + SystemsSeedOffset);
  if (auto started = state.partner.lineage().start(start.partner, stats, state.clock); !started) {
    return started;
  }
  resetPlaythrough(parts, start, choice);
  state.playing = true;
  for (const std::unique_ptr<SessionSystem>& system : parts.desc.systems) {
    if (auto started = system->startNewGame(*this); !started) {
      state.playing = false;
      return started;
    }
  }
  parts.care->routeEvents();
  parts.hooks.newGame(start.partner);
  return {};
}

bool GameSession::playing() const {
  return parts_->state->playing;
}

void GameSession::tick(double realSeconds) {
  SessionParts& parts = *parts_;
  parts.hooks.beginFrame();
  parts.rules->follow();
  parts.field->followMap();
  const ClockStep step = parts.world->advance(realSeconds);
  if (parts.state->playing) {
    liveClockStep(parts, step);
  }
  parts.care->routeEvents();
  parts.autosave->advance(realSeconds);
  parts.autosave->writeRequested();
}

} // namespace dwe::session
