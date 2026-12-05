#include <BattleAdapter.hpp>
#include <BattleCombatant.hpp>
#include <BattleMoves.hpp>
#include <BattleState.hpp>
#include <CardsAdapter.hpp>
#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldNpcSpawns.hpp>
#include <InventoryAdapter.hpp>
#include <MapDocument.hpp>
#include <RaiseTable.hpp>
#include <SceneComponents.hpp>
#include <ScriptVm.hpp>
#include <SessionFieldFacts.hpp>
#include <SessionMapHeadLines.hpp>
#include <ShopJobAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "Composition.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "common.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "core/ui/Messages.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "play/BattleStart.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayInputApi.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "state_trace.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "story_set_command.hpp"
#include "story_state_json.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

namespace {

std::string_view poseName(game::battle::Pose pose) {
  using game::battle::Pose;
  switch (pose) {
  case Pose::Standing:
    return "standing";
  case Pose::Walking:
    return "walking";
  case Pose::Attacking:
    return "attacking";
  case Pose::Charging:
    return "charging";
  case Pose::HitReaction:
    return "hit";
  case Pose::Blocking:
    return "blocking";
  case Pose::Stunned:
    return "stunned";
  case Pose::Squashed:
    return "squashed";
  case Pose::Disobeying:
    return "disobeying";
  case Pose::Fainting:
    return "fainting";
  case Pose::Fainted:
    return "fainted";
  }
  return "unknown";
}

} // namespace

core::Result<void> PlayControls::mapEditable() const {
  if (parts_.scenes.battleScreen.active()) {
    return core::fail("a battle is running");
  }
  if (playing::storyBusy(parts_)) {
    return core::fail("a story script is running");
  }
  return {};
}

core::Result<bool> PlayControls::previewMap(const std::string& mapId, std::string text,
                                            const std::optional<std::string>& pack) {
  if (auto editable = mapEditable(); !editable) {
    return std::unexpected{editable.error()};
  }
  assets::MapPatchText patch{.pack = pack.value_or("preview"),
                             .baseRights = false,
                             .file = "preview",
                             .text = std::move(text)};
  if (pack && parts_.core.context.files != nullptr) {
    for (const assets::MountedPack& mounted : parts_.core.context.files->packs()) {
      if (mounted.manifest.id == *pack) {
        patch.baseRights = assets::hasBaseRights(mounted.origin, mounted.manifest.layer);
      }
    }
  }
  auto previewed = parts_.core.scene->parts().maps.mapPreviewer.previewMap(mapId, std::move(patch));
  if (previewed && !*previewed) {
    playing::refreshMinimap(parts_);
  }
  return previewed;
}

core::Result<bool> PlayControls::clearPreview() {
  const bool inPlace = parts_.core.scene->parts().maps.mapPreviewer.preview() &&
                       parts_.core.scene->parts().maps.mapPreviewer.preview()->onlyCollision;
  if (parts_.core.scene->parts().maps.mapPreviewer.preview()) {
    if (auto editable = mapEditable(); !editable) {
      return std::unexpected{editable.error()};
    }
  }
  auto cleared = parts_.core.scene->parts().maps.mapPreviewer.clearPreview();
  if (cleared && *cleared && inPlace) {
    playing::refreshMinimap(parts_);
  }
  return cleared;
}

core::Result<void> PlayControls::storySet(const StoryWrite& write) {
  session::StoryAdapter* story = parts_.core.game.systems.world.story;
  if (story == nullptr) {
    return core::fail(std::string{messages::NoStory});
  }
  if (story->scriptRunning()) {
    return core::fail("a story script is running");
  }
  return applyStoryWrite(story->state(), write);
}

core::Result<void> PlayControls::storyRun(const StoryRun& run) {
  session::StoryAdapter* story = parts_.core.game.systems.world.story;
  game::story::StoryRunner* runner = story != nullptr ? story->runner() : nullptr;
  if (runner == nullptr || story->host() == nullptr) {
    return core::fail(std::string{messages::NoStory});
  }
  if (story->scriptRunning()) {
    return core::fail("a story script is running");
  }
  const game::story::SectionRef section{.script = run.script, .section = run.section};
  if (run.code) {
    if (auto staged = story->host()->modules().stageSection(section, *run.code, run.pack);
        !staged) {
      return staged;
    }
  }
  if (runner->request(section, game::story::StartTiming::NextFrame) !=
      game::story::RequestOutcome::Accepted) {
    story->host()->modules().unstageSection();
    return core::fail("the story did not take the section");
  }
  return {};
}

ControlLive PlayControls::live() const {
  ControlLive live;
  const game::field::Field& field = parts_.core.scene->field();
  live.mode = parts_.scenes.battleScreen.battle() != nullptr ? "battle" : "field";
  live.map = field.terrain().mapId();
  live.busy = playing::storyBusy(parts_);
  if (const auto& preview = parts_.core.scene->parts().maps.mapPreviewer.preview()) {
    live.preview = preview->map;
  }
  const auto poseOf = [](glm::vec3 position, float yaw) {
    return ControlPose{.x = position.x, .y = position.y, .z = position.z, .yaw = yaw};
  };
  live.player = poseOf(field.actors().host().state().position, field.actors().host().state().yaw);
  live.partner =
      poseOf(field.actors().partner().state().position, field.actors().partner().state().yaw);
  const entt::registry& registry = parts_.core.scene->queries().world().registry();
  live.npcs.reserve(field.npcs().roster().bodies().size());
  for (const game::field::NpcBody& body : field.npcs().roster().bodies()) {
    const auto& transform = registry.get<scene::Transform>(body.entity);
    live.npcs.push_back({.id = body.scriptId, .pose = poseOf(transform.position, transform.yaw)});
  }
  for (const game::field::PlayerId id : parts_.core.scene->parts().coop.coopViews.coopPlayers()) {
    if (const auto drawn = parts_.core.scene->parts().coop.coopViews.coopDrawnPose(id)) {
      live.players.push_back({.id = id, .pose = poseOf(drawn->position, drawn->yaw)});
    }
  }
  if (const render::MapCamera* camera = parts_.core.scene->parts().view.camera.camera();
      camera != nullptr && camera->scale() > 0.0F) {
    const glm::vec2 size = camera->viewportSize() / camera->scale();
    live.view = ControlView{
        .x = camera->scroll().x, .y = camera->scroll().y, .width = size.x, .height = size.y};
  }
  return live;
}

core::Result<void> PlayControls::reloadMap(std::optional<std::int32_t> exit) {
  if (auto editable = mapEditable(); !editable) {
    return editable;
  }
  // Edited and new story modules and patches load on the map's next section.
  if (session::StoryAdapter* story = parts_.core.game.systems.world.story) {
    if (auto reloaded = story->reloadScripts(); !reloaded) {
      return reloaded;
    }
  }
  return parts_.core.scene->parts().maps.mapEntry.reloadMap(exit);
}

StoryStateView PlayControls::storyStateView() const {
  StoryStateView view;
  view.map = parts_.core.scene->field().terrain().mapId();
  if (session::StoryAdapter* story = parts_.core.game.systems.world.story) {
    view.state = story->state();
    view.busy = story->scriptRunning();
    view.stage = std::string{story->lock().stage()};
    if (const game::story::StoryRunner* runner = story->runner()) {
      view.mapScript = runner->map().script();
      view.sections = runner->sections().lines();
    }
  }
  if (const render::MapCamera* camera = parts_.core.scene->parts().view.camera.camera()) {
    const render::MapCameraDesc& desc = camera->desc();
    view.camera = StoryCameraView{.eye = desc.eye,
                                  .target = desc.target,
                                  .focalLength = desc.focalLength,
                                  .backgroundSize = desc.backgroundSize,
                                  .viewport = camera->viewportSize(),
                                  .scale = camera->scale(),
                                  .scroll = camera->scroll()};
  }
  return view;
}

TraceFrame PlayControls::traceFrame(std::uint64_t tick, const input::InputState& input) const {
  TraceFrame frame;
  frame.tick = tick;
  frame.seconds = static_cast<double>(tick) * TickSeconds;
  constexpr std::array<std::pair<std::string_view, std::uint32_t>, 8> Buttons{{
      {"move_up", trace_buttons::Up},
      {"move_right", trace_buttons::Right},
      {"move_down", trace_buttons::Down},
      {"move_left", trace_buttons::Left},
      {"confirm", trace_buttons::Cross},
      {"cancel", trace_buttons::Circle},
      {"menu", trace_buttons::Triangle},
      {"walk", trace_buttons::Square},
  }};
  for (const auto& [action, bit] : Buttons) {
    if (input.isDown(action)) {
      frame.buttons |= bit;
    }
  }
  const game::field::Field& field = parts_.core.scene->field();
  frame.map = field.terrain().mapId();
  frame.player = TraceCharacter{.position = field.actors().host().state().position,
                                .yaw = field.actors().host().state().yaw,
                                .id = {}};
  frame.partner = TraceCharacter{.position = field.actors().partner().state().position,
                                 .yaw = field.actors().partner().state().yaw,
                                 .id = {}};
  const entt::registry& registry = parts_.core.scene->queries().world().registry();
  for (const game::field::NpcBody& body : field.npcs().roster().bodies()) {
    const auto& transform = registry.get<scene::Transform>(body.entity);
    frame.npcs.push_back(
        {.position = transform.position, .yaw = transform.yaw, .id = body.scriptId});
  }
  if (const game::battle::Battle* battle = parts_.scenes.battleScreen.battle()) {
    TraceBattle traced;
    traced.frame = battle->state().frame;
    traced.rolls = battle->rollState();
    if (parts_.core.context.ui != nullptr) {
      const ui::UiValue phase = parts_.core.context.ui->setting(BattlePhaseSetting);
      if (const auto* text = std::get_if<std::string>(&phase)) {
        traced.phase = *text;
      }
    }
    for (game::battle::FighterId id = 0; id < battle->state().fighters.size(); ++id) {
      const game::battle::Fighter& fighter = battle->state().fighters[id];
      std::optional<TraceFighter::Orders> orders;
      if (const game::battle::FolderFighter* own = battle->folderOf(id)) {
        orders = TraceFighter::Orders{
            .phase = static_cast<std::int32_t>(own->phase),
            .frames = own->phaseFrames,
            .queued = static_cast<std::int32_t>(own->queue.size()),
            .stance = static_cast<std::int32_t>(own->stance),
            .lastEnd = static_cast<std::int32_t>(own->lastEnd),
            .lastProblem = static_cast<std::int32_t>(own->lastProblem),
            .bar = own->defenseBar,
        };
      }
      traced.fighters.push_back({
          .x = fighter.position.x,
          .z = fighter.position.z,
          .yaw = assets::yawOfDirection(
              {static_cast<float>(fighter.facing.x), 0.0F, static_cast<float>(fighter.facing.z)}),
          .hp = fighter.hp,
          .mp = fighter.mp,
          .maxHp = fighter.stats.maxHp,
          .maxMp = fighter.stats.maxMp,
          .offense = fighter.stats.offense,
          .defense = fighter.stats.defense,
          .speed = fighter.stats.speed,
          .brain = fighter.stats.brain,
          .pose = std::string{poseName(fighter.pose)},
          .pending = fighter.pendingDamage,
          .move = fighter.attack ? battle->moves().at(fighter.attack->move).index : -1,
          .orders = orders,
      });
    }
    frame.battle = std::move(traced);
  }
  return frame;
}

} // namespace dwe::app
