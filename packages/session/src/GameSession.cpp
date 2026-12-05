#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <NeedDeadlines.hpp>
#include <PartnerAreaResponse.hpp>
#include <PartnerRules.hpp>
#include <RulesetRandom.hpp>
#include <SaveSettings.hpp>
#include <SessionMessages.hpp>
#include <SessionMusic.hpp>
#include <SessionSlotNames.hpp>
#include <SessionSound.hpp>
#include <StoryAdapter.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "save_sections.hpp"
#include "session_state.hpp"

namespace dwe::session {

namespace {

using game::partner::EventKind;
using game::partner::PartnerEvent;
using game::save::AutosaveReason;
using messages::formatMessage;

ruleset::ClockAdvance joined(const ruleset::ClockAdvance& first,
                             const ruleset::ClockAdvance& second) {
  return {.frames = first.frames + second.frames,
          .minutes = first.minutes + second.minutes,
          .hours = first.hours + second.hours,
          .days = first.days + second.days,
          .years = first.years + second.years};
}

// The slot list's label of a save: the partner's species, then the map.
constexpr std::string_view LabelSeparator = " ";

// The roll of a chance in percent (tamer.c: addTamerLevel rolls randomLimit(100)).
constexpr std::int32_t PercentRoll = 100;

// clock.c: tickPlaytime: a minute is 1200 frames (one real minute at the original's 20 frames a
// second, measured: 140 frames in 420 vblanks); the hours stop at 999 and the minutes then stay at
// 59, so the count never shows past 999:59.
constexpr double MaxPlaySeconds = ((999.0 * 60.0) + 59.0) * 60.0 + 59.0;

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

// The music mode is the story's variable 245 (script_interp.c: handleMusicOverride, PSTAT_245);
// without a story it is 0, the day and night songs.
std::function<std::int64_t()>
musicModeOf(const std::vector<std::unique_ptr<SessionSystem>>& systems) {
  constexpr std::int32_t MusicModeVariable = 245;
  const StoryAdapter* story = nullptr;
  for (const auto& system : systems) {
    if (const auto* found = dynamic_cast<const StoryAdapter*>(system.get()); found != nullptr) {
      story = found;
    }
  }
  return [story]() -> std::int64_t {
    return story == nullptr ? 0 : story->state().variable(MusicModeVariable).value_or(0);
  };
}

} // namespace

std::optional<FieldPlace> SessionState::currentPlace() const {
  if (field != nullptr && !field->terrain().mapId().empty()) {
    const game::field::CharacterState player = field->actors().host().state();
    const game::field::CharacterState follower = field->actors().partner().state();
    const std::span<const std::size_t> gone = field->npcs().absences().goneUntilReload();
    return FieldPlace{.map = field->terrain().mapId(),
                      .spawn = {.position = player.position, .yaw = player.yaw},
                      .partner =
                          assets::SpawnPoint{.position = follower.position, .yaw = follower.yaw},
                      .goneNpcs = {gone.begin(), gone.end()}};
  }
  return savedPlace;
}

std::optional<FieldPlace> SessionState::continuePlace() const {
  std::optional<FieldPlace> place = currentPlace();
  if (place && clearedMap) {
    place->map = *clearedMap;
    place->goneNpcs.clear();
  }
  return place;
}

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
  if (auto ready = session->setUp(); !ready) {
    return std::unexpected{ready.error()};
  }
  return session;
}

GameSession::GameSession(SessionDesc desc, ruleset::RulesetStore store)
    : desc_(std::move(desc)), store_(std::move(store)), seed_(desc_.seed) {
  if (desc_.sound != nullptr && desc_.files != nullptr) {
    sound_ = std::make_unique<SessionSound>(*desc_.sound, *desc_.files);
    sound_->attachPartner(
        [this] { return state_ ? state_->partner.state().species : std::string{}; });
    music_ = std::make_unique<SessionMusic>(
        *desc_.sound, *desc_.files, MusicFacts{.mode = musicModeOf(desc_.systems), .hour = [this] {
                                                 return state_ ? state_->clock.time().hour : 0;
                                               }});
  }
}

GameSession::~GameSession() = default;

game::story::SoundPort* GameSession::sound() {
  return sound_.get();
}

SessionMusic* GameSession::music() {
  return music_.get();
}

void GameSession::useSceneSounds(std::optional<std::int32_t> soundId) {
  if (sound_) {
    sound_->useSceneBank(soundId);
  }
}

void GameSession::keepPartnerSounds(std::int64_t slot, std::optional<std::string> species) {
  if (sound_) {
    sound_->keepPartnerBank(slot, std::move(species));
  }
}

void GameSession::startBattleSounds() {
  if (sound_) {
    sound_->startBattleBank();
  }
}

void GameSession::endBattleSounds(bool won) {
  if (sound_) {
    sound_->endBattleBank(won);
  }
}

void GameSession::useSpeciesSounds(std::int64_t slot, std::int32_t type) {
  if (sound_) {
    sound_->useSpeciesBank(slot, type);
  }
}

void GameSession::useEnemySounds(std::span<const std::string> species) {
  if (sound_) {
    sound_->useEnemyBanks(species);
  }
}

void GameSession::useAllySounds(std::span<const std::string> species) {
  if (sound_) {
    sound_->useAllyBanks(species);
  }
}

void GameSession::keepPartnerSounds(std::optional<std::string> species) {
  // The partner's voice (vlall) and body (vball) slots.
  constexpr std::int64_t PartnerVoiceSlot = 3;
  constexpr std::int64_t PartnerSlot = 4;
  if (sound_) {
    sound_->keepPartnerBank(PartnerVoiceSlot, species);
    sound_->keepPartnerBank(PartnerSlot, std::move(species));
  }
}

core::Result<void> GameSession::setUp() {
  const ruleset::Ruleset& current = store_.current();
  auto species = speciesOf(desc_, current);
  if (!species) {
    return std::unexpected{species.error()};
  }
  species_ = std::move(*species);
  if (desc_.files != nullptr) {
    auto starting = assets::loadNewGameStats(*desc_.files);
    if (!starting) {
      return core::fail(formatMessage(messages::NewGameStatsFailed, starting.error().message));
    }
    newGameStats_ = std::move(*starting);
  }
  auto clockRules = ruleset::readClockRules(current);
  if (!clockRules) {
    return std::unexpected{clockRules.error()};
  }
  auto partnerRules = game::partner::loadPartnerRules(current);
  if (!partnerRules) {
    return std::unexpected{partnerRules.error()};
  }
  state_ = std::make_unique<SessionState>(*clockRules, std::move(*partnerRules), *species_, seed_);
  if (desc_.storage != nullptr) {
    auto settings = game::save::loadSaveSettings(*desc_.files);
    if (!settings) {
      return core::fail(formatMessage(messages::SaveSettingsFailed, settings.error().message));
    }
    slots_.emplace(*desc_.storage, *settings);
    autosave_.emplace(game::save::AutosaveRules{});
  }
  if (auto read = readRules(); !read) {
    return read;
  }
  rulesRevision_ = store_.revision();
  return registerSaveSections();
}

core::Result<void> GameSession::readRules() {
  const ruleset::Ruleset& current = store_.current();
  auto clockRules = ruleset::readClockRules(current);
  if (!clockRules) {
    return std::unexpected{clockRules.error()};
  }
  auto partnerRules = game::partner::loadPartnerRules(current);
  if (!partnerRules) {
    return std::unexpected{partnerRules.error()};
  }
  auto sessionRules = readSessionRules(current);
  if (!sessionRules) {
    return std::unexpected{sessionRules.error()};
  }
  auto autosaveRules = game::save::readAutosaveRules(current);
  if (!autosaveRules) {
    return std::unexpected{autosaveRules.error()};
  }
  game::randomizer::RandomizerRules randomizerRules;
  if (const ruleset::Section* section = current.section(game::randomizer::RandomizerSection)) {
    auto read = game::randomizer::readRandomizerRules(*section);
    if (!read) {
      return std::unexpected{read.error()};
    }
    randomizerRules = std::move(*read);
  }
  state_->clock.setRules(*clockRules);
  state_->partnerRules = std::move(*partnerRules);
  state_->partner.setRules(state_->partnerRules);
  state_->rules = std::move(*sessionRules);
  state_->randomizer.setRules(std::move(randomizerRules));
  if (autosave_) {
    autosave_->setRules(*autosaveRules);
  }
  for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
    if (auto read = system->readRules(current); !read) {
      return read;
    }
  }
  return {};
}

void GameSession::followRules() {
  if (store_.revision() == rulesRevision_) {
    return;
  }
  rulesRevision_ = store_.revision();
  if (auto read = readRules(); !read) {
    core::logError("{}", formatMessage(messages::RulesRefused, read.error().message));
    return;
  }
  core::logInfo("{}", formatMessage(messages::RulesChanged, rulesRevision_));
}

core::Result<void> GameSession::registerSaveSections() {
  serializers_ = std::make_unique<sections::SessionSerializers>(*state_);
  if (auto added = serializers_->addTo(sections_); !added) {
    return added;
  }
  for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
    if (auto added = system->addSaveSections(sections_); !added) {
      return added;
    }
  }
  return {};
}

game::partner::PartnerStats GameSession::startingStats(const NewGameRules& start) const {
  using game::partner::Stat;
  if (!newGameStats_) {
    // No extracted data: the ruleset's own stats, with HP and MP full.
    return {.base = start.stats,
            .currentHp = start.stats[Stat::Hp],
            .currentMp = start.stats[Stat::Mp]};
  }
  // What the new-game script sets (dg 193: SET_STAT for the partner's type, or the other run).
  const assets::StartingStats& set = newGameStats_->statsOf(start.partner);
  game::partner::PartnerStats stats{.base = {}, .currentHp = set.hp, .currentMp = set.mp};
  stats.base[Stat::Hp] = set.maxHp;
  stats.base[Stat::Mp] = set.maxMp;
  stats.base[Stat::Offense] = set.offense;
  stats.base[Stat::Defense] = set.defense;
  stats.base[Stat::Speed] = set.speed;
  stats.base[Stat::Brain] = set.brains;
  return stats;
}

core::Result<void> GameSession::startNewGame(const NewGameChoice& choice) {
  NewGameRules start = state_->rules.newGame;
  if (!choice.partner.empty()) {
    // main.c: main raises 3 or 0x11 as the opening's answer picked (readPStat(0xFE)).
    core::logDebug("[port:story] main (main.c:3445): the opening picked partner {}",
                   choice.partner);
    start.partner = choice.partner;
  }
  state_->randomizer.setSettings(desc_.randomizer);
  if (auto starter = state_->randomizer.starter(start.partner, rookies())) {
    core::logInfo("{}", formatMessage(messages::RandomStarter, start.partner, *starter));
    start.partner = std::move(*starter);
  }
  ruleset::GameClock& clock = state_->clock;
  const double speed = clock.speed();
  const bool running = clock.running();
  clock = ruleset::GameClock{clock.rules()};
  clock.setSpeed(speed);
  clock.setRunning(running);

  const game::partner::PartnerStats stats = startingStats(start);
  if (species_->find(start.partner) == nullptr) {
    return core::fail(formatMessage(messages::UnknownStartSpecies, start.partner));
  }
  // The same seed starts the same playthrough, whatever came before in this session.
  state_->partner.restoreRandomState(ruleset::Random{seed_}.state());
  state_->random.reseed(seed_ + SystemsSeedOffset);
  if (auto started = state_->partner.start(start.partner, stats, clock); !started) {
    return started;
  }
  state_->tamer = {.level = start.tamerLevel};
  state_->savedPlace.reset();
  state_->cleared = false;
  state_->clearedMap.reset();
  state_->mode = desc_.modeId;
  state_->battle = desc_.battle;
  file_ = {};
  file_.header.created = now();
  homeSlot_.reset();
  playSeconds_ = 0.0;
  names_ = {.tamer = choice.tamerName, .partner = choice.partnerName};
  partnerEvents_.clear();
  tamerLevelAward_.reset();
  state_->playing = true;
  for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
    if (auto started = system->startNewGame(*this); !started) {
      state_->playing = false;
      return started;
    }
  }
  routePartnerEvents();
  hooks_.newGame(start.partner);
  return {};
}

core::Result<void> GameSession::load(game::save::SlotId slot, bool fromBackup) {
  if (!slots_) {
    return core::fail(std::string{messages::NoStorage});
  }
  auto file = fromBackup ? slots_->loadBackup(slot) : slots_->load(slot);
  if (!file) {
    const std::string name =
        fromBackup ? game::save::slotBackupName(slot) : game::save::slotFileName(slot);
    return core::fail(formatMessage(messages::LoadFailed, name, file.error().message));
  }
  if (auto loaded = loadFile(*file); !loaded) {
    return loaded;
  }
  if (slot.kind == game::save::SlotKind::Manual) {
    homeSlot_ = slot;
  }
  return {};
}

core::Result<void> GameSession::loadFile(const game::save::SaveFile& file) {
  if (file.header.rulesetId != store_.current().id()) {
    if (auto selected = store_.select(file.header.rulesetId); !selected) {
      return core::fail(
          formatMessage(messages::RulesetFailed, file.header.rulesetId, selected.error().message));
    }
    followRules();
  }
  state_->playing = false;
  if (auto read = sections_.read(file); !read) {
    return read;
  }
  file_ = file;
  homeSlot_ = manualSlotFromName(file.header.summary.slot);
  names_ = {.tamer = file.header.summary.tamer, .partner = file.header.summary.nickname};
  playSeconds_ = static_cast<double>(file.header.playSeconds);
  partnerEvents_.clear();
  tamerLevelAward_.reset();
  state_->playing = true;
  for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
    system->afterLoad(*this);
  }
  hooks_.loaded();
  return {};
}

core::Result<game::save::SaveFile> GameSession::saveFile() const {
  if (!state_->playing) {
    return core::fail(std::string{messages::NoPartner});
  }
  game::save::SaveFile file = file_;
  file.header = headerNow();
  if (auto written = sections_.write(file); !written) {
    return std::unexpected{written.error()};
  }
  return file;
}

std::optional<game::save::SavedSection> GameSession::takeUnreadSection(std::string_view name) {
  if (sections_.version(name) != 0) {
    return std::nullopt;
  }
  const auto found = file_.sections.find(name);
  if (found == file_.sections.end()) {
    return std::nullopt;
  }
  game::save::SavedSection section = std::move(found->second);
  file_.sections.erase(found);
  return section;
}

core::Result<void> GameSession::save(game::save::SlotId slot) {
  if (!slots_) {
    return core::fail(std::string{messages::NoStorage});
  }
  const std::optional<game::save::SlotId> previousHome = homeSlot_;
  if (slot.kind == game::save::SlotKind::Manual) {
    homeSlot_ = slot;
  }
  if (state_->playing) {
    for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
      system->beforeSave(*this);
    }
  }
  auto file = saveFile();
  if (!file) {
    homeSlot_ = previousHome;
    return core::fail(
        formatMessage(messages::SaveFailed, game::save::slotFileName(slot), file.error().message));
  }
  if (auto saved = slots_->save(slot, *file); !saved) {
    homeSlot_ = previousHome;
    return core::fail(
        formatMessage(messages::SaveFailed, game::save::slotFileName(slot), saved.error().message));
  }
  file_ = std::move(*file);
  ++savesWritten_;
  return {};
}

bool GameSession::playing() const {
  return state_->playing;
}

void GameSession::tick(double realSeconds) {
  hooks_.beginFrame();
  followRules();
  followMap();
  advanceGameTime(realSeconds);
  routePartnerEvents();
  advanceAutosaveWindow(realSeconds);
  followSaveHold(realSeconds);
  writeRequestedAutosave();
}

void GameSession::tickHeldPlayer(double realSeconds) {
  if (clockShare_ == ClockShare::Host) {
    runWorldPastHeldPlayer(realSeconds);
  }
}

bool GameSession::savesHeld() const {
  const game::field::Field* field = state_->field;
  if (field == nullptr) {
    return false;
  }
  const game::partner::Partner& partner = state_->partner;
  return field->stage().holds().heldForCare() ||
         (partner.alive() && partner.state().stats.currentHp == 0);
}

void GameSession::followSaveHold(double realSeconds) {
  if (!savesHeld()) {
    saveHeldSeconds_ = 0.0;
    return;
  }
  const bool waited = saveHeldSeconds_ < SaveWaitLimitSeconds;
  saveHeldSeconds_ += realSeconds;
  if (waited && saveHeldSeconds_ >= SaveWaitLimitSeconds) {
    core::logWarning("{}", formatMessage(messages::SaveWaitOver, SaveWaitLimitSeconds));
  }
}

bool GameSession::savesWait() const {
  return savesHeld() && saveHeldSeconds_ < SaveWaitLimitSeconds;
}

void GameSession::countPlayTime(double realSeconds) {
  if (!state_->playing) {
    return;
  }
  playSeconds_ = std::min(playSeconds_ + realSeconds, MaxPlaySeconds);
}

void GameSession::advanceGameTime(double realSeconds) {
  // The field stops game time during a map change (tamer.c: stopGameTime); without a field it
  // always runs. In co-op a training course holds its player only: the world's clock runs on
  // (apps/docs/architecture/coop-training.md). On the co-op host a script of its own holds only its
  // player: the world's clock runs on for the others while its partner stands (T7); a guest's
  // clock follows the world's through its own talk the same way.
  const bool shared = clockShare_ != ClockShare::Own;
  const bool timeRuns = state_->field == nullptr ||
                        state_->field->actors().timing().gameTimeRan() || (shared && courseHeld_);
  ruleset::ClockAdvance advance{};
  ruleset::ClockAdvance stood{};
  if (hostHeldByOwnScript()) {
    runWorldPastHeldPlayer(realSeconds);
  } else {
    if (timeRuns) {
      stood = liveStoodTime();
    }
    if (clockShare_ == ClockShare::Guest) {
      follower_.pass(realSeconds);
      if (timeRuns) {
        advance = followWorld(realSeconds);
      } else if (heldByOwnScript() && follower_.heard()) {
        stoodFrames_ += followWorld(realSeconds).frames;
      }
    } else if (timeRuns) {
      advance = state_->clock.advance(realSeconds);
      if (clockShare_ == ClockShare::Host && jumpFrames_ > 0) {
        core::logInfo("[coop] every player is busy: the world's clock jumps {} frames",
                      jumpFrames_);
        advance = joined(advance, state_->clock.advanceFrames(std::exchange(jumpFrames_, 0)));
      }
    }
    clockRan_ = timeRuns && state_->clock.running() && state_->clock.speed() > 0.0;
  }
  if (!state_->playing) {
    return;
  }
  // clock.c: tickGameClock ends with updateBGM while game time runs.
  if (timeRuns && music_) {
    music_->updateBgm();
  }
  // The partner does not live again what it lived ahead of the world: a course's hour, or a
  // guest's own night before it went back to the world's time.
  const ruleset::ClockAdvance care = unlived(advance);
  if (shared) {
    startSkippedDays(advance, care);
  }
  state_->partner.tick(state_->clock, care, careContext());
  const ruleset::ClockAdvance crossed = joined(stood, care);
  for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
    system->tick(*this, crossed);
  }
}

bool GameSession::hostHeldByOwnScript() const {
  return clockShare_ == ClockShare::Host && (heldByOwnScript() || heldByOwnMapChange());
}

bool GameSession::heldByOwnMapChange() const {
  const game::field::Field* field = state_->field;
  return roamsFree_ && !courseHeld_ && field != nullptr && field->transition().fadeProtected() &&
         !field->actors().timing().gameTimeRan();
}

bool GameSession::heldByOwnScript() const {
  const game::field::Field* field = state_->field;
  return !courseHeld_ && field != nullptr && field->stage().holds().heldByScript() &&
         !field->actors().timing().gameTimeRan() && !field->transition().mapChangePending();
}

void GameSession::runWorldPastHeldPlayer(double realSeconds) {
  ruleset::GameClock& clock = state_->clock;
  stoodFrames_ += clock.advance(realSeconds).frames;
  clockRan_ = clock.running() && clock.speed() > 0.0;
}

ruleset::ClockAdvance GameSession::liveStoodTime() {
  const std::int64_t owed = std::exchange(stoodFrames_, 0);
  if (owed <= 0 || !state_->playing) {
    return {};
  }
  const ruleset::GameClock& clock = state_->clock;
  const std::int64_t now = clock.elapsedFrames();
  const std::int64_t framesPerHour = clock.rules().framesPerMinute * ruleset::MinutesPerHour;
  const std::int64_t hours = framesPerHour > 0 ? owed / framesPerHour : 0;
  const std::int64_t frames = owed - (hours * framesPerHour);
  core::logInfo("[coop] the host's partner lives the {} frames the world ran while its player was "
                "held",
                owed);
  if (hours > 0) {
    ruleset::GameClock then = clock;
    then.restore(now - owed, 0.0);
    state_->partner.skipHours(static_cast<std::int32_t>(hours), then);
  }
  ruleset::GameClock replay = clock;
  replay.restore(now - frames, 0.0);
  const ruleset::ClockAdvance lived = replay.advanceFrames(frames);
  state_->partner.tick(clock, lived, careContext());
  daysUntil_ = std::max(daysUntil_, now);
  return lived;
}

ruleset::ClockAdvance GameSession::followWorld(double realSeconds) {
  ruleset::GameClock& clock = state_->clock;
  if (!follower_.heard()) {
    // Before the host's first word the guest's clock runs on its own, from the host's world it
    // started with.
    return clock.advance(realSeconds);
  }
  const ruleset::ClockRules& rules = clock.rules();
  const ClockFollow step =
      follower_.follow(clock.elapsedFrames(), rules.framesPerSecond, rules.framesPerMinute);
  const bool first = !std::exchange(followedWorld_, true);
  worldJumped_ = worldJumped_ || first || step.backTo || step.skippedHours > 0;
  if (step.backTo) {
    core::logInfo("[coop] the guest's clock goes back to the world's: frame {} to {}",
                  clock.elapsedFrames(), *step.backTo);
    livedUntil_ = std::max(livedUntil_, clock.elapsedFrames());
    daysUntil_ = std::max(daysUntil_, clock.elapsedFrames());
    clock.restore(*step.backTo, 0.0);
    return {};
  }
  const auto framesPerHour =
      static_cast<std::int64_t>(rules.framesPerMinute) * ruleset::MinutesPerHour;
  if (step.skippedHours > 0 && livedUntil_ > clock.elapsedFrames()) {
    // A partner ahead of the world plays the skip as frames: what it lived already is not paid
    // twice (an all-busy jump of the world, or the host's sleep while the partner leads).
    return clock.advanceFrames((step.skippedHours * framesPerHour) + step.frames);
  }
  if (step.skippedHours > 0) {
    // The host slept or a story skipped time: the guest's partner skips those hours as a script's
    // time skip does (partner_impl.c: skipHours), and does not live them frame by frame. The first
    // word only sets the guest's clock: its partner was not in that world for those hours (#459).
    core::logInfo("[coop] the world {} {} hours: the guest's clock follows",
                  first ? "is ahead by" : "skipped", step.skippedHours);
    if (state_->playing && !first) {
      state_->partner.skipHours(step.skippedHours, clock);
    }
    clock.restore(clock.elapsedFrames() + (step.skippedHours * framesPerHour),
                  clock.pendingFrames());
    livedUntil_ = std::max(livedUntil_, clock.elapsedFrames());
    daysUntil_ = std::max(daysUntil_, clock.elapsedFrames());
  }
  return clock.advanceFrames(step.frames);
}

std::int64_t GameSession::framesPerHour() const {
  return static_cast<std::int64_t>(state_->clock.rules().framesPerMinute) * ruleset::MinutesPerHour;
}

void GameSession::startSkippedDays(const ruleset::ClockAdvance& advance,
                                   const ruleset::ClockAdvance& care) {
  const std::int64_t now = state_->clock.elapsedFrames();
  const std::int64_t perDay = framesPerHour() * ruleset::HoursPerDay;
  const std::int64_t from = std::max(now - advance.frames, daysUntil_);
  const std::int64_t to = now - care.frames;
  daysUntil_ = std::max(daysUntil_, now);
  if (perDay <= 0 || to <= from || !state_->playing) {
    return;
  }
  for (std::int64_t midnight = ((from / perDay) + 1) * perDay; midnight <= to; midnight += perDay) {
    ruleset::GameClock then = state_->clock;
    then.restore(midnight, 0.0);
    core::logInfo("[coop] the world's midnight at frame {} starts the partner's day while it leads "
                  "the world",
                  midnight);
    state_->partner.startWorldDay(then);
  }
}

std::int64_t GameSession::partnerLeadFrames() const {
  if (clockShare_ == ClockShare::Own) {
    return 0;
  }
  return std::max<std::int64_t>(livedUntil_ - state_->clock.elapsedFrames(), 0);
}

std::int32_t GameSession::partnerLeadMinutes() const {
  const std::int64_t perMinute = state_->clock.rules().framesPerMinute;
  if (perMinute <= 0) {
    return 0;
  }
  return static_cast<std::int32_t>((partnerLeadFrames() + perMinute - 1) / perMinute);
}

void GameSession::jumpWorld(std::int32_t minutes) {
  if (clockShare_ != ClockShare::Host || minutes <= 0) {
    return;
  }
  jumpFrames_ += static_cast<std::int64_t>(minutes) * state_->clock.rules().framesPerMinute;
}

ruleset::ClockAdvance GameSession::unlived(const ruleset::ClockAdvance& advance) const {
  const std::int64_t now = state_->clock.elapsedFrames();
  if (livedUntil_ <= now - advance.frames) {
    return advance;
  }
  ruleset::ClockAdvance rest = advance;
  rest.frames = std::max<std::int64_t>(now - livedUntil_, 0);
  return rest;
}

void GameSession::shareClock(ClockShare share) {
  if (share == clockShare_) {
    return;
  }
  clockShare_ = share;
  follower_.reset();
  livedUntil_ = 0;
  daysUntil_ = 0;
  courseFrom_.reset();
  courseAwarded_ = false;
  jumpFrames_ = 0;
  stoodFrames_ = 0;
  followedWorld_ = false;
  worldJumped_ = false;
}

void GameSession::hearWorldClock(const WorldTime& time) {
  if (clockShare_ == ClockShare::Guest) {
    follower_.hear(time);
  }
}

bool GameSession::aheadOfWorld() const {
  if (clockShare_ != ClockShare::Guest) {
    return false;
  }
  const ruleset::ClockRules& rules = state_->clock.rules();
  return follower_
      .follow(state_->clock.elapsedFrames(), rules.framesPerSecond, rules.framesPerMinute)
      .backTo.has_value();
}

std::optional<double> GameSession::secondsAheadOfWorld() const {
  if (clockShare_ != ClockShare::Guest) {
    return std::nullopt;
  }
  const ruleset::ClockRules& rules = state_->clock.rules();
  return follower_.waitSeconds(state_->clock.elapsedFrames(), rules.framesPerSecond,
                               rules.framesPerMinute);
}

WorldTime GameSession::worldTime() const {
  return {.elapsedFrames = state_->clock.elapsedFrames(),
          .running = clockRan_,
          .speed = state_->clock.speed()};
}

void GameSession::holdForCourse(bool held) {
  if (held == courseHeld_) {
    return;
  }
  courseHeld_ = held;
  if (clockShare_ == ClockShare::Own) {
    return;
  }
  const std::int64_t now = state_->clock.elapsedFrames();
  if (held) {
    courseFrom_ = livedUntil_;
    courseAwarded_ = false;
    livedUntil_ = std::max(livedUntil_, now) + framesPerHour();
    return;
  }
  if (courseFrom_ && !courseAwarded_) {
    core::logInfo("[coop] a course let go without its award gives its partner's hour back");
    livedUntil_ = std::max(*courseFrom_, now);
  }
  courseFrom_.reset();
}

bool GameSession::playerFree() const {
  const game::field::Field* field = state_->field;
  return field == nullptr ||
         (field->actors().timing().gameTimeRan() && !field->transition().mapChangePending() &&
          !field->stage().holds().heldByScript() && !field->stage().holds().heldForCare() &&
          field->stage().holds().heldForItem() == game::field::ItemHold::None);
}

game::partner::CareContext GameSession::careContext() const {
  // partner_impl.c: tickDeathCondition and tickConditions wait for tamerGetState() == 0 and
  // IS_SCRIPT_PAUSED == 1, and run only in the partner's normal state, not in a care scene
  // (partner.c: partnerTickNormal); a chest's notice stands the partner idle (tamer.c:
  // tamerTickTakeChest, partnerSetState(0xb)). A field plays the partner's pile scene (partner.c:
  // tickWildPoop).
  const game::field::Field* field = state_->field;
  return {.tamerIdle = playerFree(),
          .scriptIdle = !scriptRunning_,
          .area = area_,
          .partnerNormal = field == nullptr ||
                           (!field->stage().holds().heldForCare() &&
                            field->stage().holds().heldForItem() != game::field::ItemHold::Chest),
          .fieldScenes = field != nullptr};
}

void GameSession::attachField(const game::field::Field& field) {
  state_->field = &field;
  lastMap_ = field.terrain().mapId();
  // followMap only sees later maps: slot 8 takes the bank of the map the field starts on here.
  if (sound_) {
    sound_->enterMap(lastMap_);
  }
  area_ = areaOfFieldMap();
  if (state_->playing) {
    hooks_.mapEntered(lastMap_, std::nullopt);
  }
}

void GameSession::detachField() {
  state_->savedPlace = state_->currentPlace();
  state_->field = nullptr;
  lastMap_.clear();
  area_ = game::partner::AreaResponse::Neutral;
}

const std::optional<FieldPlace>& GameSession::savedPlace() const {
  return state_->savedPlace;
}

std::optional<FieldPlace> GameSession::currentPlace() const {
  return state_->currentPlace();
}

const std::string& GameSession::mode() const {
  return state_->mode;
}

const game::randomizer::Randomizer& GameSession::randomizer() const {
  return state_->randomizer;
}

std::vector<std::string> GameSession::roster() const {
  std::vector<std::string> ids;
  for (const auto& [id, care] : species_->species()) {
    ids.push_back(id);
  }
  return ids;
}

std::vector<std::string> GameSession::rookies() const {
  std::vector<std::string> ids;
  for (const auto& [id, care] : species_->species()) {
    if (care.level == game::partner::Level::Rookie) {
      ids.push_back(id);
    }
  }
  return ids;
}

const std::string& GameSession::battleSystem() const {
  return state_->battle;
}

core::Result<void> GameSession::setBattleSystem(std::string_view battle) {
  if (battle != game::modes::ClassicBattle && battle != game::modes::FolderBattle) {
    return core::fail(messages::formatMessage(messages::UnknownBattleSystem, battle));
  }
  state_->battle = std::string{battle};
  return {};
}

bool GameSession::gameCleared() const {
  return state_->cleared;
}

void GameSession::markGameCleared(std::optional<std::string> continueMap) {
  core::logDebug("[port:save] gameClearSave (main_menu.c:5322): MAIN_STATE 2, continues on {}",
                 continueMap.value_or("the current map"));
  state_->cleared = true;
  state_->clearedMap = std::move(continueMap);
}

void GameSession::resumeStory() {
  if (state_->cleared) {
    core::logDebug("[port:save] openSaveMachine (main_menu.c:5276): MAIN_STATE 1");
  }
  state_->cleared = false;
  state_->clearedMap.reset();
}

void GameSession::followMap() {
  if (state_->field == nullptr || state_->field->terrain().mapId() == lastMap_) {
    return;
  }
  const bool changed = !lastMap_.empty();
  const std::string previous =
      std::exchange(lastMap_, std::string{state_->field->terrain().mapId()});
  if (sound_) {
    sound_->enterMap(lastMap_);
  }
  // The original works the area out on every map load (map.c: loadMap), also when a script loads
  // the map the player is on again; only a new map id gets here, so a species that changed on the
  // map keeps the old response until the next different map.
  area_ = areaOfFieldMap();
  if (!changed || !state_->playing) {
    return;
  }
  // partner.c: setupPartnerOnWarp starts the area effects again on every map.
  state_->partner.enterMap();
  hooks_.mapLeft(previous, lastMap_);
  hooks_.mapEntered(lastMap_, previous);
  requestAutosave(AutosaveReason::MapChange);
}

game::partner::AreaResponse GameSession::areaOfFieldMap() const {
  if (state_->field == nullptr) {
    return game::partner::AreaResponse::Neutral;
  }
  return game::partner::areaResponseOf(state_->field->terrain().regions(),
                                       state_->partner.species().favoredRegion);
}

void GameSession::routePartnerEvents() {
  if (!state_->playing) {
    return;
  }
  // Routing can cause more events (a death's rebirth): they are routed in turn.
  for (std::vector<PartnerEvent> events = state_->partner.takeEvents(); !events.empty();
       events = state_->partner.takeEvents()) {
    for (const PartnerEvent& event : events) {
      routePartnerEvent(event);
      for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
        system->routePartnerEvent(*this, event);
      }
      partnerEvents_.push_back(event);
    }
  }
}

void GameSession::routePartnerEvent(const PartnerEvent& event) {
  switch (event.kind) {
  case EventKind::Slept:
    requestAutosave(AutosaveReason::PartnerSleep);
    break;
  case EventKind::NewDay: {
    requestAutosave(AutosaveReason::NewDay);
    const ruleset::GameTime time = state_->clock.time();
    hooks_.newDay(time.year, time.day);
    break;
  }
  case EventKind::TamerLevelChanged:
    changeTamerLevel(event.value);
    break;
  case EventKind::Died:
    if (rebirthByStory_) {
      core::logDebug("[port:death] tickDeathCondition (partner_impl.c:1918): the story plays the "
                     "death and asks for the rebirth");
    } else {
      rebirthPartner();
    }
    break;
  default:
    break;
  }
}

void GameSession::addTamerLevel(std::int32_t chancePercent, std::int32_t amount) {
  if (state_->random.below(PercentRoll) >= chancePercent) {
    return;
  }
  // tamer.c: addTamerLevel announces the change when the new level, before it is kept within the
  // limits, is still within them (TAMER_LEVEL_AWARD_PENDING; up for a positive amount).
  const TamerRules& rules = state_->rules.tamer;
  const std::int32_t level = state_->tamer.level + amount;
  if (level >= rules.levelMin && level <= rules.levelMax) {
    tamerLevelAward_ = amount >= 1 ? TamerLevelChange::Up : TamerLevelChange::Down;
    core::logDebug("[port:medals] addTamerLevel (tamer.c:1309): level {} -> {}, announced",
                   state_->tamer.level, level);
  }
  changeTamerLevel(amount);
}

void GameSession::setTamerLevel(std::int32_t level) {
  changeTamerLevel(level - state_->tamer.level);
}

void GameSession::setTamerRecord(const TamerRecord& record) {
  state_->tamer.record = record;
}

void GameSession::changeTamerLevel(std::int32_t change) {
  // tamer.c: addTamerLevel keeps the level within its limits.
  const TamerRules& rules = state_->rules.tamer;
  state_->tamer.level = std::clamp(state_->tamer.level + change, rules.levelMin, rules.levelMax);
}

void GameSession::rebirthPartner(std::optional<std::size_t> egg) {
  if (auto reborn = state_->partner.rebirth(state_->clock, state_->tamer.level, egg); !reborn) {
    core::logError("{}", formatMessage(messages::RebirthFailed, reborn.error().message));
    return;
  }
  state_->tamer.raised = std::min(state_->tamer.raised + 1, MaxRaisedCount);
  requestAutosave(AutosaveReason::PartnerReborn);
}

void GameSession::afterCommand() {
  routePartnerEvents();
  writeRequestedAutosave();
}

void GameSession::eatPoop(std::int32_t pileSize) {
  state_->partner.eatPoop(pileSize);
  afterCommand();
}

void GameSession::leaveWildPile() {
  state_->partner.leaveWildPile();
  afterCommand();
}

void GameSession::finishWildPoop() {
  state_->partner.finishWildPoop();
  afterCommand();
}

void GameSession::afterSystemCommand() {
  afterCommand();
}

PraiseOrScold GameSession::praiseOrScold(bool scolded) const {
  const game::partner::MoodState& mood = state_->partner.state().mood;
  return {
      .scolded = scolded, .disciplineBefore = mood.discipline, .happinessBefore = mood.happiness};
}

void GameSession::afterPraiseOrScold(const PraiseOrScold& event) {
  for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
    system->afterPraiseOrScold(*this, event);
  }
  afterCommand();
}

void GameSession::requestAutosave(AutosaveReason reason) {
  if (autosave_) {
    autosave_->requestAutosave(reason);
  }
}

std::optional<Autosave> GameSession::takeAutosaved() {
  return std::exchange(autosaved_, std::nullopt);
}

void GameSession::setAutosaveEnabled(bool enabled) {
  if (autosave_) {
    autosave_->setEnabled(enabled);
  }
}

std::optional<game::save::SlotId> GameSession::autosaveSlot() const {
  if (homeSlot_) {
    const game::save::SlotInfo home = slots_->info(*homeSlot_);
    const bool ours = home.state == game::save::SlotInfo::State::Empty ||
                      (home.state == game::save::SlotInfo::State::Saved && home.header &&
                       home.header->created == file_.header.created);
    if (ours) {
      return homeSlot_;
    }
  }
  return slots_->firstEmptySlot();
}

void GameSession::advanceAutosaveWindow(double realSeconds) {
  if (autosave_) {
    autosave_->advance(static_cast<float>(realSeconds));
  }
}

void GameSession::writeRequestedAutosave() {
  if (!autosave_) {
    return;
  }
  // A dwe safety rule (savesWait): the request stays pending until the care scene or wake ends.
  if (savesWait()) {
    if (autosave_->pending() && !std::exchange(autosaveWaitLogged_, true)) {
      core::logDebug("{}", messages::AutosaveWaitsForCare);
    }
    return;
  }
  autosaveWaitLogged_ = false;
  std::optional<std::vector<AutosaveReason>> reasons = autosave_->takeRequest();
  if (!reasons || !slots_ || !state_->playing) {
    return;
  }
  // The playthrough's own slot, so the autosave and the player's saves are one save
  // (apps/docs/architecture/save.md); the summary written names it.
  const std::optional<game::save::SlotId> slot = autosaveSlot();
  if (!slot) {
    ++autosavesSkipped_;
    core::logWarning("{}", messages::AutosaveNoFreeSlot);
    autosaved_ = Autosave{.slot = std::nullopt, .reasons = std::move(*reasons)};
    return;
  }
  const std::optional<game::save::SlotId> previousHome = std::exchange(homeSlot_, slot);
  auto file = saveFile();
  if (!file) {
    homeSlot_ = previousHome;
    core::logError("{}", formatMessage(messages::AutosaveFailed, file.error().message));
    return;
  }
  file->header.autosaveReasons = game::save::autosaveReasonNames(*reasons);
  if (auto written = slots_->save(*slot, *file); !written) {
    homeSlot_ = previousHome;
    core::logError("{}", formatMessage(messages::AutosaveFailed, written.error().message));
    return;
  }
  file_ = std::move(*file);
  ++savesWritten_;
  autosaved_ = Autosave{.slot = slot, .reasons = std::move(*reasons)};
  core::logInfo("{}", formatMessage(messages::Autosaved, game::save::slotFileName(*slot)));
}

game::save::SaveHeader GameSession::headerNow() const {
  const std::optional<FieldPlace> place = state_->continuePlace();
  game::save::SaveSummary summary{.slot = homeSlot_ ? slotName(*homeSlot_) : std::string{},
                                  .tamer = names_.tamer,
                                  .species = state_->partner.state().species,
                                  .nickname = names_.partner,
                                  .map = place ? place->map : std::string{},
                                  .mode = state_->mode,
                                  .randomizer =
                                      state_->randomizer.settings().active()
                                          ? game::randomizer::runCode(state_->randomizer.settings())
                                          : std::string{}};
  std::string label = summary.species;
  if (place) {
    label += LabelSeparator;
    label += place->map;
  }
  return {.gameVersion = desc_.gameVersion,
          .rulesetId = store_.current().id(),
          .created = file_.header.created,
          .updated = now(),
          .playSeconds = static_cast<std::int64_t>(std::floor(playSeconds_)),
          .label = std::move(label),
          .summary = std::move(summary),
          .autosaveReasons = {}};
}

std::chrono::sys_seconds GameSession::now() const {
  return desc_.wallClock ? desc_.wallClock() : std::chrono::sys_seconds{};
}

ruleset::GameClock& GameSession::clock() {
  return state_->clock;
}

const ruleset::GameClock& GameSession::clock() const {
  return state_->clock;
}

const SessionRules& GameSession::sessionRules() const {
  return state_->rules;
}

const game::partner::PartnerRules& GameSession::partnerRules() const {
  return state_->partnerRules;
}

game::partner::Partner& GameSession::partner() {
  return state_->partner;
}

const game::partner::Partner& GameSession::partner() const {
  return state_->partner;
}

PartnerView GameSession::partnerView() const {
  PartnerView view = viewOf(state_->partner, state_->partnerRules.care);
  view.nickname = names_.partner;
  view.area = area_;
  view.needDeadlines =
      game::partner::needDeadlinesOf(state_->partner.state(), state_->partnerRules.care, clock());
  return view;
}

const TamerState& GameSession::tamer() const {
  return state_->tamer;
}

ruleset::Random& GameSession::random() {
  return state_->random;
}

std::vector<PartnerEvent> GameSession::takePartnerEvents() {
  return std::exchange(partnerEvents_, {});
}

bool GameSession::refuses(const game::partner::ItemOffer& offer) {
  const bool refused = state_->partner.refuses(offer);
  afterCommand();
  return refused;
}

void GameSession::feed(const game::partner::FoodEffect& food) {
  state_->partner.eat(food, state_->clock);
  afterCommand();
}

bool GameSession::cure(const game::partner::CureEffect& cure) {
  const bool cured = state_->partner.cure(cure);
  afterCommand();
  return cured;
}

void GameSession::scold() {
  const PraiseOrScold event = praiseOrScold(true);
  state_->partner.scold();
  afterPraiseOrScold(event);
}

void GameSession::praise() {
  const PraiseOrScold event = praiseOrScold(false);
  state_->partner.praise();
  afterPraiseOrScold(event);
}

void GameSession::useToilet() {
  state_->partner.useToilet();
  afterCommand();
}

core::Result<void> GameSession::sleep(const game::partner::SleepContext& context) {
  if (auto slept = fallAsleep(context); !slept) {
    return slept;
  }
  wakeUp();
  return {};
}

bool GameSession::canSleep() const {
  return state_->partner.canSleep() || resumesNight();
}

bool GameSession::resumesNight() const {
  return clockShare_ == ClockShare::Guest && brokenNight_ && state_->partner.alive() &&
         state_->clock.elapsedFrames() < brokenNight_->morning;
}

void GameSession::resumeNight() {
  const GuestNight night = *std::exchange(brokenNight_, std::nullopt);
  const std::int64_t now = state_->clock.elapsedFrames();
  const std::int64_t length = night.morning - night.start;
  const std::int64_t ahead = std::clamp<std::int64_t>(night.morning - now, 0, length);
  const auto share = [&](std::int32_t rest) {
    return length > 0 ? static_cast<std::int32_t>(rest * ahead / length) : 0;
  };
  const GuestNight given{.start = now,
                         .morning = night.morning,
                         .hp = share(night.hp),
                         .mp = share(night.mp),
                         .tiredness = share(night.tiredness)};
  core::logInfo("[coop] back to bed {} frames before the partner's morning: it gets that part of "
                "its rest back",
                ahead);
  state_->partner.regainRest(given.hp, given.mp, given.tiredness);
  state_->clock.restore(night.morning, 0.0);
  guestNight_ = given;
  afterCommand();
}

core::Result<void> GameSession::fallAsleep(const game::partner::SleepContext& context) {
  if (!state_->partner.canSleep()) {
    if (resumesNight()) {
      resumeNight();
      return {};
    }
    return core::fail(std::string{messages::NotSleepy});
  }
  brokenNight_.reset();
  const game::partner::PartnerStats stats = state_->partner.state().stats;
  const std::int32_t tiredness = state_->partner.state().mood.tiredness;
  const std::int64_t start = state_->clock.elapsedFrames();
  state_->partner.sleep(state_->clock, context);
  guestNight_.reset();
  if (clockShare_ == ClockShare::Guest) {
    const game::partner::PartnerState& after = state_->partner.state();
    guestNight_ = GuestNight{.start = start,
                             .morning = state_->clock.elapsedFrames(),
                             .hp = after.stats.currentHp - stats.currentHp,
                             .mp = after.stats.currentMp - stats.currentMp,
                             .tiredness = tiredness - after.mood.tiredness};
  }
  afterCommand();
  return {};
}

void GameSession::wakeEarly() {
  const std::optional<GuestNight> night = std::exchange(guestNight_, std::nullopt);
  if (!night || night->morning <= night->start) {
    return;
  }
  const ruleset::ClockRules& rules = state_->clock.rules();
  const std::int64_t world =
      follower_.worldFrames(rules.framesPerSecond).value_or(state_->clock.elapsedFrames());
  if (world >= night->morning - (WorldClockFollower::BackAfterMinutes * rules.framesPerMinute)) {
    return;
  }
  const std::int64_t length = night->morning - night->start;
  const std::int64_t slept = std::clamp<std::int64_t>(world - night->start, 0, length);
  const auto unslept = [&](std::int32_t rest) {
    return static_cast<std::int32_t>(rest - (rest * slept / length));
  };
  core::logInfo("[coop] woke early after {} of {} frames of the night: the partner keeps that part "
                "of its rest",
                slept, length);
  const GuestNight lost{.start = world,
                        .morning = night->morning,
                        .hp = unslept(night->hp),
                        .mp = unslept(night->mp),
                        .tiredness = unslept(night->tiredness)};
  state_->partner.loseRest(lost.hp, lost.mp, lost.tiredness);
  brokenNight_ = lost;
  afterCommand();
}

void GameSession::wakeUp() {
  guestNight_.reset();
  for (const std::unique_ptr<SessionSystem>& system : desc_.systems) {
    system->afterWakeUp(*this);
  }
  afterCommand();
}

core::Result<game::partner::TrainingResult>
GameSession::train(const game::partner::TrainingRequest& request) {
  game::partner::TrainingRequest session = request;
  session.sharedClock = session.sharedClock || clockShare_ != ClockShare::Own;
  if (clockShare_ == ClockShare::Own) {
    auto trained = state_->partner.train(session, state_->clock);
    afterCommand();
    return trained;
  }
  // The hour is the partner's own: its sleepiness and unhappy-lifetime checks read the partner's
  // time, the world's plus its lead before this course.
  ruleset::GameClock partnerTime = state_->clock;
  const std::int64_t start = courseHeld_ ? livedUntil_ - framesPerHour()
                                         : std::max(livedUntil_, partnerTime.elapsedFrames());
  if (start > partnerTime.elapsedFrames()) {
    partnerTime.restore(start, 0.0);
  }
  auto trained = state_->partner.train(session, partnerTime);
  if (trained && courseHeld_) {
    courseAwarded_ = true;
  } else if (trained) {
    livedUntil_ = start + framesPerHour();
  }
  afterCommand();
  return trained;
}

} // namespace dwe::session
