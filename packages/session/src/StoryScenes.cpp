#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <EvolutionAdapter.hpp>
#include <EvolutionTables.hpp>
#include <GameSession.hpp>
#include <NpcOrders.hpp>
#include <SessionMessages.hpp>
#include <SessionStoryLua.hpp>
#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <StoryScenes.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "story_death.hpp"
#include "story_routines/routines.hpp"
#include "story_scenes_context.hpp"

namespace dwe::session {

using game::partner::EventKind;
using game::story::BattleOutcome;
using game::story::PartnerScene;
using game::story::ScriptedBattle;

game::story::StoryStatePort& StoryScenesContext::state() const {
  game::story::StoryStatePort* port = desc.story->statePort();
  DWE_ASSERT(port != nullptr);
  return *port;
}

game::story::StoryRunner& StoryScenesContext::runner() const {
  game::story::StoryRunner* runner = desc.story->runner();
  DWE_ASSERT(runner != nullptr);
  return *runner;
}

std::int64_t StoryScenesContext::variable(std::int64_t variable) const {
  auto value = state().variable(variable);
  if (!value) {
    core::logWarning("{}", value.error().message);
    return 0;
  }
  return *value;
}

std::int64_t StoryScenesContext::operand() const {
  return variable(rules.operandVariable);
}

bool StoryScenesContext::trigger(std::int64_t trigger) const {
  return state().trigger(trigger).value_or(false);
}

namespace {

// Builds the scenes' systems and publishes them in the story's VM once it is there.
void bindScenes(StoryScenesContext& scenes, GameSession& session) {
  scenes.session = &session;
  if (!scenes.enabled || scenes.ports.published || scenes.desc.story->host() == nullptr ||
      scenes.desc.story->statePort() == nullptr) {
    return;
  }
  StoryScenePorts& ports = scenes.ports;
  ports.published = true;
  session.care().setRebirthByStory(scenes.rules.death.has_value());
  ports.battlePort = makeSceneBattlePort(scenes);
  ports.partnerPort = makeScenePartnerPort(scenes);
  ports.battles = std::make_unique<game::story::StoryBattles>(scenes.state(), *ports.battlePort,
                                                              scenes.screens, scenes.rules.battle);
  ports.partner = std::make_unique<game::story::PartnerRoutines>(scenes.state(), *ports.partnerPort,
                                                                 scenes.sync, scenes.rules.partner);
  ports.propOrders = makePropOrders(scenes);
  if (auto registered = registerOpeningRoutines(scenes); !registered) {
    core::logError("{}", registered.error().message);
  }
  StoryAdapter* story = scenes.desc.story;
  auto published = story->host()->publishSceneApi({
      .routines = &scenes.routines,
      .battles = ports.battles.get(),
      .partner = ports.partner.get(),
      .freeze = [story] { story->runner()->freezeWorld(); },
  });
  if (!published) {
    core::logError("{}", published.error().message);
  }
  if (auto props = story->host()->publishPropApi(*ports.propOrders); !props) {
    core::logError("{}", props.error().message);
  }
}

void askForDeath(StoryScenesContext& scenes, const GameSession& session) {
  // partner_impl.c: tickDeathCondition and the sickness's lost life call the death section once the
  // player is free and no script runs; a story battle lost goes there itself, and its scene clears
  // the request.
  if (!scenes.rules.death.has_value()) {
    return;
  }
  StoryDeathState& death = scenes.death;
  if (session.partner().alive()) {
    death.dying = false;
  } else if (!death.dying) {
    // A dead partner whose death section has not run, as a game saved during the death loads:
    // tickDeathCondition asks again while the partner is dead.
    death.deathPending = true;
  }
  if (!death.deathPending || scenes.runner().busy() || !session.field().playerFree()) {
    return;
  }
  const StoryDeathRules& rules = *scenes.rules.death;
  const game::story::SectionRef section{.script = game::story::StoryRunner::MapHeadScript,
                                        .section = rules.section};
  if (scenes.desc.story->request(section, game::story::StartTiming::NextFrame) !=
      game::story::RequestOutcome::Accepted) {
    return;
  }
  // The partner counts as dying once the section starts its scene (PARTNER_STATE 8): until then
  // tickDeathCondition calls the section again, as when a map entry drops it before it starts.
  death.deathPending = false;
  if (auto cleared = scenes.state().setVariable(rules.clearedVariable, 0); !cleared) {
    core::logWarning("{}", cleared.error().message);
  }
  core::logDebug("[port:death] tickDeathCondition (partner_impl.c:1918): section {} of the "
                 "map-head script, variable {} cleared",
                 rules.section, rules.clearedVariable);
}

void watchRecruits(StoryScenesContext& scenes, GameSession& session) {
  std::vector<bool>& recruits = scenes.marks.recruits;
  const auto count = static_cast<std::size_t>(std::max<std::int64_t>(scenes.rules.recruitCount, 0));
  const bool first = recruits.size() != count;
  recruits.resize(count, false);
  for (std::size_t species = 0; species < count; ++species) {
    const bool joined =
        scenes.trigger(scenes.rules.firstRecruitTrigger + static_cast<std::int64_t>(species));
    if (joined && !recruits[species] && !first) {
      // The original's recruits are the story's triggers; the city grows from them in the
      // map-head sections. The engine autosaves on a new resident.
      core::logDebug("[port:story] recruit: species {} joined the city (trigger {})", species,
                     scenes.rules.firstRecruitTrigger + static_cast<std::int64_t>(species));
      session.autosave().requestAutosave(game::save::AutosaveReason::RecruitJoin);
    }
    recruits[species] = joined;
  }
}

} // namespace

StoryScenes::StoryScenes(StoryScenesDesc desc)
    : context_{std::make_unique<StoryScenesContext>(desc)} {
  context_->ports.screensSave = makeScreensSerializer(context_->screens);
}

StoryScenes::~StoryScenes() = default;

core::Result<void> StoryScenes::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{ScreensSaveName}, *context_->ports.screensSave,
                      game::save::MigrationChain{});
}

StorySceneSetup& StoryScenes::setup() {
  return context_->setup;
}

StorySceneRequests& StoryScenes::requests() {
  return context_->requests;
}

ruleset::SectionChecks StoryScenes::sectionChecks() const {
  return {
      {std::string{StoryScenesSection}, [](const ruleset::Section& section) -> core::Result<void> {
         if (auto read = readStoryScenesRules(section); !read) {
           return std::unexpected{read.error()};
         }
         return {};
       }}};
}

core::Result<void> StoryScenes::readRules(const ruleset::Ruleset& rules) {
  StoryScenesContext& scenes = *context_;
  DWE_ASSERT(scenes.desc.story != nullptr);
  const ruleset::Section* section = rules.section(StoryScenesSection);
  if (section == nullptr) {
    core::logInfo("{}", messages::StoryScenesOff);
    scenes.enabled = false;
    return {};
  }
  auto read = readStoryScenesRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  scenes.rules = std::move(*read);
  if (scenes.setup.chainOverride) {
    scenes.rules.newGameChain = *scenes.setup.chainOverride;
  }
  scenes.enabled = true;
  // New rules keep the place: a ruleset reloaded in play does not forget where the player came
  // from.
  const game::story::ScreenPlace kept = scenes.screens.place();
  scenes.screens = game::story::ScreenHistory{scenes.rules.screens};
  scenes.screens.restore(kept);
  scenes.desc.story->newGame().seed(scenes.rules.newGameChain == NewGameChain::Seeded);
  scenes.desc.story->saves().setFixedFightTrigger(scenes.rules.battle.fixedFightTrigger);
  scenes.digimon.reset();
  if (const assets::AssetId* table = rules.table(game::evolution::DigimonTableRole)) {
    if (auto digimon = assets::loadDigimonTable(scenes.desc.story->files(), *table)) {
      scenes.digimon = std::move(*digimon);
    }
  }
  return {};
}

core::Result<void> StoryScenes::startNewGame(GameSession& session) {
  StoryScenesContext& scenes = *context_;
  bindScenes(scenes, session);
  if (!scenes.ports.published) {
    return {};
  }
  scenes.screens.start(scenes.rules.newGameMap, scenes.rules.newGameExit);
  scenes.ports.battles->restoreCounters({});
  scenes.marks.recruits.clear();
  scenes.death = {};
  scenes.requests.egg.reset();
  // main.c: main runs the first map's map-head section once the new game is set up
  // (runMapHeadScript(0xCC)); the field does when it enters that map (newGameStart).
  core::logDebug("[port:story] initializeMap (map.c:3936): screen {} exit {}, chain={}",
                 scenes.rules.newGameMap, scenes.rules.newGameExit,
                 scenes.rules.newGameChain == NewGameChain::Original ? "original" : "seeded");
  return {};
}

void StoryScenes::tick(GameSession& session, const ruleset::ClockAdvance& /*advance*/) {
  StoryScenesContext& scenes = *context_;
  bindScenes(scenes, session);
  if (!scenes.ports.published) {
    return;
  }
  watchRecruits(scenes, session);
  askForDeath(scenes, session);
  dropRoutineSoundsOnNewMap(scenes, session);
}

void StoryScenes::routePartnerEvent(GameSession& /*session*/,
                                    const game::partner::PartnerEvent& event) {
  if (playsDeath() && (event.kind == EventKind::LostLife || event.kind == EventKind::Died) &&
      deathEventAsksForSection(context_->death.dying)) {
    context_->death.deathPending = true;
  }
}

std::optional<ScriptedBattle> StorySceneRequests::takeBattleRequest() {
  return std::exchange(battleRequest, std::nullopt);
}

void StorySceneRequests::battleFinished(BattleOutcome outcome) {
  core::logDebug("[port:battle] BTL_battleMain (battle_main.c:1832) returned {}",
                 static_cast<int>(outcome));
  battleOutcome = outcome;
}

std::optional<StoryScreenRequest> StorySceneRequests::takeScreenRequest() {
  if (screenRequests.empty()) {
    return std::nullopt;
  }
  StoryScreenRequest request = screenRequests.front();
  screenRequests.pop_front();
  return request;
}

std::optional<StoryPropRequest> StorySceneRequests::takePropRequest() {
  if (propRequests.empty()) {
    return std::nullopt;
  }
  StoryPropRequest request = propRequests.front();
  propRequests.pop_front();
  return request;
}

std::optional<PartnerSceneRequest> StorySceneRequests::takePartnerScene() {
  return std::exchange(partnerScene, std::nullopt);
}

bool StorySceneRequests::takeGameEnded() {
  return std::exchange(gameEnded, false);
}

void StorySceneRequests::chooseEgg(std::size_t chosen) {
  core::logDebug("[port:death] DOO2_tickEggInput (doo2.c:739): egg {} taken", chosen);
  egg = chosen;
}

void StoryScenes::screenClosed(std::optional<game::story::SectionRef> jump) {
  context_->requests.screenOpen = false;
  context_->requests.screenJump = jump;
  if (std::exchange(context_->death.rebirthAfterEggBox, false) &&
      context_->ports.partnerPort != nullptr) {
    // The egg box a rebirth with no lives left opened first: the rebirth goes on with its egg.
    context_->ports.partnerPort->startScene(PartnerScene::LostAllLives, std::nullopt);
  }
}

std::optional<MistLook> StoryScenes::mistOn(std::int32_t screen) {
  StoryScenesContext& scenes = *context_;
  const bool story = scenes.desc.story != nullptr && scenes.desc.story->statePort() != nullptr;
  return mistThisFrame(screen, scenes.marks.mist, story && scenes.trigger(MistGoneTrigger),
                       story && scenes.trigger(SewerMistGoneTrigger));
}

void StoryScenes::partnerSceneFinished() {
  context_->sync.finish();
  if (context_->desc.story != nullptr) {
    context_->desc.story->field().setPartnerSync(true);
  }
}

bool StoryScenes::playsDeath() const {
  return context_->ports.published && context_->rules.death.has_value();
}

game::story::ScreenHistory& StoryScenes::screens() {
  return context_->screens;
}

const game::story::BattleCounters& StoryScenes::battleCounters() const {
  static const game::story::BattleCounters none{};
  return context_->ports.battles ? context_->ports.battles->counters() : none;
}

game::story::SceneSync& StoryScenes::sceneSync() {
  return context_->sync;
}

const StoryScenesRules& StoryScenes::rules() const {
  return context_->rules;
}

std::optional<NewGameStart> StoryScenes::newGameStart() const {
  const StoryScenesContext& scenes = *context_;
  if (!scenes.enabled || scenes.rules.newGameChain != NewGameChain::Original) {
    return std::nullopt;
  }
  return NewGameStart{.map = scenes.rules.newGameMap, .exit = scenes.rules.newGameExit};
}

} // namespace dwe::session
