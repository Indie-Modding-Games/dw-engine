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

namespace {

// script_value.c: scriptIdToEntityId: the player and the partner have fixed script ids.
constexpr std::int64_t PlayerScriptId = 0xFD;
constexpr std::int64_t PartnerScriptId = 0xFC;
// start_battle's pan back onto the player after a victory: SCRIPT_MOVEMENT[10].speed = 0xa, the
// frames tickCameraMovement takes (script_interp.c:1952).
constexpr std::int64_t CameraReturnFrames = 10;
constexpr std::int64_t PlayerEntity = 0;
constexpr std::int64_t PartnerEntity = 1;

constexpr std::string_view ScreenKey = "screen";
constexpr std::string_view ExitKey = "exit";
constexpr std::string_view PreviousScreenKey = "previous_screen";
constexpr std::string_view PreviousExitKey = "previous_exit";

class ScreensSerializer final : public game::save::SectionSerializer {
public:
  explicit ScreensSerializer(game::story::ScreenHistory& screens) : screens_{&screens} {}

  [[nodiscard]] core::Result<core::YamlNode> write() const override {
    const game::story::ScreenPlace& place = screens_->place();
    core::YamlNode root = core::YamlNode::mapping();
    root.set(std::string{ScreenKey}, core::YamlNode::scalar(std::to_string(place.screen)));
    root.set(std::string{ExitKey}, core::YamlNode::scalar(std::to_string(place.exit)));
    root.set(std::string{PreviousScreenKey},
             core::YamlNode::scalar(std::to_string(place.previousScreen)));
    root.set(std::string{PreviousExitKey},
             core::YamlNode::scalar(std::to_string(place.previousExit)));
    return root;
  }

  core::Result<void> read(const core::YamlNode& state) override {
    assets::YamlReader reader;
    game::story::ScreenPlace place;
    if (reader.expectKeys(state, ScreensSaveName,
                          {ScreenKey, ExitKey, PreviousScreenKey, PreviousExitKey})) {
      place.screen = reader.integer<std::int32_t>(reader.field(state, ScreenKey));
      place.exit = reader.integer<std::int32_t>(reader.field(state, ExitKey));
      place.previousScreen = reader.integer<std::int32_t>(reader.field(state, PreviousScreenKey));
      place.previousExit = reader.integer<std::int32_t>(reader.field(state, PreviousExitKey));
    }
    auto read = reader.finish(place, ScreensSaveName);
    if (!read) {
      return std::unexpected{read.error()};
    }
    screens_->restore(*read);
    return {};
  }

  // A save from before the section: the field's next map starts the history over.
  core::Result<void> readMissing() override {
    screens_->forget();
    return {};
  }

private:
  game::story::ScreenHistory* screens_;
};

// The battles the story asks the app for.
class SceneBattlePort final : public game::story::StoryBattlePort {
public:
  explicit SceneBattlePort(StoryScenesContext& scenes) : scenes_{&scenes} {}

  [[nodiscard]] std::optional<std::int64_t> entityOf(std::int64_t scriptId) const override {
    if (scriptId == PlayerScriptId) {
      return PlayerEntity;
    }
    if (scriptId == PartnerScriptId) {
      return PartnerEntity;
    }
    // A field NPC's entity is FirstNpcInstance + its slot: the app tells apart by it the NPCs
    // that share a script id.
    if (!std::in_range<std::int32_t>(scriptId)) {
      return std::nullopt;
    }
    return scenes_->desc.story->npcs().npcEntity(static_cast<std::int32_t>(scriptId));
  }

  [[nodiscard]] std::optional<std::int64_t> fighterOf(std::int64_t scriptId) override {
    if (scriptId == PlayerScriptId || scriptId == PartnerScriptId ||
        !std::in_range<std::int32_t>(scriptId)) {
      return entityOf(scriptId);
    }
    return scenes_->desc.story->npcs().fighter(static_cast<std::int32_t>(scriptId));
  }

  [[nodiscard]] std::optional<std::int64_t> talkedTo() const override {
    if (const auto talked = scenes_->desc.story->npcs().talkedTo()) {
      return *talked;
    }
    return std::nullopt;
  }

  [[nodiscard]] std::optional<std::int64_t> talkedEntity() const override {
    return scenes_->desc.story->npcs().talkedEntity();
  }

  [[nodiscard]] std::optional<std::int64_t> sectionOwner() const override {
    const game::story::StoryRunner* runner = scenes_->desc.story->runner();
    if (runner == nullptr || runner->sections().empty()) {
      return std::nullopt;
    }
    return runner->sections().top().section;
  }

  void startBattle(const ScriptedBattle& battle) override {
    core::logDebug("[port:battle] startBattle (tamer.c:832): {} enemies, fixed={} tamerless={}",
                   battle.enemies.size(), battle.fixedFight, battle.tamerless);
    scenes_->requests.battleOutcome.reset();
    scenes_->requests.battleRequest = battle;
  }

  std::optional<BattleOutcome> battleOutcome() override {
    return std::exchange(scenes_->requests.battleOutcome, std::nullopt);
  }

  // The camera's slot of the scripted moves pans back onto the player; without the moves (no
  // stage) it is over at once.
  void startCameraReturn() override {
    game::story::ScriptMotion* motion = scenes_->desc.story->field().motion();
    core::logDebug("[port:battle] start_battle won (script_interp.c:1949): the camera pans back "
                   "onto the player in {} frames, moves={}",
                   CameraReturnFrames, motion != nullptr);
    if (motion != nullptr) {
      motion->scene().cameraToCharacter(PlayerScriptId, CameraReturnFrames);
    }
  }
  [[nodiscard]] bool cameraReturned() const override {
    const game::story::ScriptMotion* motion = scenes_->desc.story->field().motion();
    return motion == nullptr || !motion->cameraMoving();
  }

  void holdAfterFixedFight() override {
    game::story::NpcOrders* orders = scenes_->desc.story->npcs().npcOrders();
    core::logDebug("[port:story] start_battle (script_interp.c:1944): fixed fight won, every NPC "
                   "held: {}",
                   orders != nullptr);
    if (orders != nullptr) {
      orders->holdAll();
    }
  }

private:
  StoryScenesContext* scenes_;
};

// The partner's scenes: the evolutions run in the session, the others on the app's screens.
class ScenePartnerPort final : public game::story::PartnerScenePort {
public:
  explicit ScenePartnerPort(StoryScenesContext& scenes) : scenes_{&scenes} {}

  void startScene(PartnerScene scene, std::optional<std::int64_t> species) override {
    if (scene == PartnerScene::ReturnFromVirus || scene == PartnerScene::EvolveTo) {
      evolve(scene, species);
      scenes_->sync.finish();
      return;
    }
    if (scene == PartnerScene::LostAllLives && waitsForEggBox()) {
      scenes_->desc.story->field().setPartnerSync(false);
      return;
    }
    if (scenes_->rules.death.has_value()) {
      startDeathScene(scene);
    }
    scenes_->desc.story->field().setPartnerSync(false);
    scenes_->requests.partnerScene = PartnerSceneRequest{.scene = scene};
  }

private:
  // A rebirth with no lives left whose egg may be chosen opens the egg box first, as section 0x47
  // does with routine 29 (doo2.c: DOO2_openEggBox), and goes on once the box closes
  // (StoryScenes::screenClosed). The script waits on the scene's sync meanwhile.
  [[nodiscard]] bool waitsForEggBox() const {
    GameSession* session = scenes_->session;
    if (!scenes_->rules.death.has_value() || session == nullptr || session->partner().alive()) {
      return false;
    }
    if (!rebirthOpensEggBox(session->partner().state().life.lives,
                            session->rules().partnerRules().life.rebirth.randomEggWithoutLives,
                            scenes_->requests.egg.has_value())) {
      return false;
    }
    constexpr std::size_t FirstEgg = 0;
    scenes_->requests.egg = FirstEgg;
    scenes_->death.rebirthAfterEggBox = true;
    scenes_->requests.screenRequests.push_back({.screen = StoryScreen::EggBox,
                                                .routine = EggBoxRoutine,
                                                .first = 0,
                                                .second = 0,
                                                .waits = true});
    core::logDebug("[port:death] DOOA_getSequenceState (dooa.c:1745): no lives left, the egg box "
                   "opens first (random_egg_without_lives off)");
    return true;
  }

  // The death section ran its scene: the lost life or the death is the app's to play; the
  // rebirth's scene gives the dead partner its new form first.
  void startDeathScene(PartnerScene scene) const {
    switch (scene) {
    case PartnerScene::Dying:
    case PartnerScene::SicknessLostLife:
    case PartnerScene::BattleLostLife:
      scenes_->death.deathPending = false;
      if (scene != PartnerScene::Dying && scenes_->session != nullptr &&
          scenes_->session->partner().health().surviveLostLife()) {
        core::logWarning("[port:death] MURD_tick (murd.c:756): the partner was counted dead with "
                         "{} lives left; it lives on after its lost life",
                         scenes_->session->partner().state().life.lives);
      }
      scenes_->death.dying = scenes_->session != nullptr && !scenes_->session->partner().alive();
      break;
    case PartnerScene::LostAllLives:
      rebirth();
      break;
    default:
      break;
    }
  }

  void rebirth() const {
    GameSession* session = scenes_->session;
    if (session == nullptr || session->partner().alive()) {
      core::logWarning("[port:death] partnerTickDying2: the partner is not dead, no rebirth");
      return;
    }
    const std::optional<std::size_t> egg = std::exchange(scenes_->requests.egg, std::nullopt);
    core::logDebug("[port:death] DOOA_getSequenceState (dooa.c:1745): egg {}",
                   egg.has_value() ? static_cast<std::int64_t>(*egg) : -1);
    session->care().rebirthPartner(egg);
  }

  void evolve(PartnerScene scene, std::optional<std::int64_t> species) const {
    EvolutionAdapter* evolution = scenes_->desc.evolution;
    GameSession* session = scenes_->session;
    if (evolution == nullptr || session == nullptr) {
      core::logWarning("[port:partner] callDigimonRoutine (partner.c:1153): no evolution to run");
      return;
    }
    if (scene == PartnerScene::ReturnFromVirus) {
      const bool changed = evolution->parts().actions.returnFromVirus(*session);
      core::logDebug("[port:partner] callDigimonRoutine 2 (partner.c:1153): back from the virus, "
                     "changed={}",
                     changed);
      return;
    }
    const std::string target = speciesId(species.value_or(-1));
    auto evolved = evolution->parts().actions.evolveByScript(*session, target);
    core::logDebug("[port:partner] callDigimonRoutine 10 (partner.c:1208): into {} ({}), "
                   "evolved={}",
                   target, species.value_or(-1), evolved.value_or(false));
    if (!evolved) {
      core::logWarning("{}", evolved.error().message);
    }
  }

  [[nodiscard]] std::string speciesId(std::int64_t number) const {
    if (scenes_->digimon) {
      for (const assets::DigimonRow& row : scenes_->digimon->digimon) {
        if (row.index == number) {
          return row.id;
        }
      }
    }
    return std::to_string(number);
  }

  StoryScenesContext* scenes_;
};

} // namespace

std::unique_ptr<game::save::SectionSerializer>
makeScreensSerializer(game::story::ScreenHistory& screens) {
  return std::make_unique<ScreensSerializer>(screens);
}

std::unique_ptr<game::story::StoryBattlePort> makeSceneBattlePort(StoryScenesContext& scenes) {
  return std::make_unique<SceneBattlePort>(scenes);
}

std::unique_ptr<game::story::PartnerScenePort> makeScenePartnerPort(StoryScenesContext& scenes) {
  return std::make_unique<ScenePartnerPort>(scenes);
}

} // namespace dwe::session
