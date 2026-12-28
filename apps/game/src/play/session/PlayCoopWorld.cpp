#include <BattleAdapter.hpp>
#include <CardsAdapter.hpp>
#include <CoopProtocol.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldNpcSpawns.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <MapDocument.hpp>
#include <SessionFieldFacts.hpp>
#include <ShopJobAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryFigures.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care/field/FieldPoop.hpp"
#include "chart_requirements.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/roam/CoopNpcMirror.hpp"
#include "coop/roam/CoopNpcPresence.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "coop/world/CoopWorldState.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayCoopApi.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "story_set_command.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

void PlayCoopWorld::setCoopMapGate(std::function<bool(std::string_view to)> gate) {
  parts_.coop.coopMapGate = std::move(gate);
  if (parts_.story.storyLink) {
    parts_.story.storyLink->setCoopMapGate(parts_.coop.coopMapGate);
  }
}

bool PlayCoopWorld::coopGroupMap(std::string_view mapId) const {
  return parts_.core.game.systems.world.story != nullptr &&
         parts_.core.game.systems.world.story->coop().coopGroupMap(mapId);
}

void PlayCoopWorld::mirrorCoopNpcs(const PresentedCoopWorld* world, net::Millis now) {
  const game::field::Field& field = parts_.core.scene->field();
  const bool sameMap = world != nullptr && world->mapId == field.terrain().mapId() &&
                       !field.transition().mapChangePending() &&
                       !parts_.core.scene->parts().coop.coopViews.movingCoopSelf();
  const session::StoryAdapter* story = parts_.core.game.systems.world.story;
  (void)parts_.coop.coopNpcMirror.show(parts_.core.scene->field().npcs(),
                                       {.world = sameMap ? world : nullptr,
                                        .mapSerial = parts_.core.scene->queries().mapSerial(),
                                        .ready = story == nullptr || !story->scriptRunning(),
                                        .battling = parts_.scenes.battleScreen.active(),
                                        .watching = parts_.coop.coopBattleHold},
                                       now);
}

void PlayCoopWorld::followCoopFacts(std::span<const CoopFactChange> facts,
                                    std::span<const CoopFactChange> ownFacts) {
  session::StoryAdapter* story = parts_.core.game.systems.world.story;
  if (story == nullptr) {
    return;
  }
  parts_.coop.coopNpcs.note(parts_.core.scene->queries().mapSerial(), facts);
  parts_.coop.coopNpcs.note(parts_.core.scene->queries().mapSerial(), ownFacts,
                            CoopNpcPresence::Origin::Own);
  if (!parts_.coop.coopNpcs.pending()) {
    return;
  }
  if (!parts_.coop.npcSpawns) {
    auto read = game::field::loadNpcSpawns(parts_.core.files);
    if (!read) {
      core::logWarning("coop: field/npc_spawns: {}", read.error().message);
    } else if (read->empty()) {
      core::logInfo("coop: the content has no field/npc_spawns (extracted by an older dwx): NPCs "
                    "follow other players' story changes on the next map load");
    }
    parts_.coop.npcSpawns = read ? std::move(*read) : std::vector<game::field::NpcSpawnRule>{};
  }
  const game::field::Field& field = parts_.core.scene->field();
  const bool ready = !field.terrain().mapId().empty() && !field.transition().mapChangePending() &&
                     !story->scriptRunning();
  game::field::GuardFacts now = session::fieldGuardFacts(
      *parts_.core.game.session, parts_.core.game.systems.raising.inventory,
      parts_.core.game.systems.raising.tools, *story);
  now.variables = [story](std::int32_t variable) -> std::optional<std::int64_t> {
    const auto value = story->state().variable(variable);
    return value ? std::optional<std::int64_t>{*value} : std::nullopt;
  };
  (void)parts_.coop.coopNpcs.follow(*parts_.coop.npcSpawns, field.terrain().mapId(),
                                    parts_.core.scene->queries().mapSerial(), ready, now,
                                    {.npcs = &parts_.core.scene->field().npcs(),
                                     .spawn = [story](const game::field::NpcSpawnRule& spawn) {
                                       return story->npcs().spawnNpc(
                                           spawn.species, static_cast<std::int64_t>(spawn.slot),
                                           spawn.autotalk);
                                     }});
}

CoopWorldView PlayCoopWorld::takeCoopWorld() {
  const game::field::Field& field = parts_.core.scene->field();
  CoopWorldView view{
      .story = parts_.core.game.systems.world.story != nullptr
                   ? &parts_.core.game.systems.world.story->state()
                   : nullptr,
      .items = parts_.core.game.systems.raising.fieldItems != nullptr
                   ? &parts_.core.game.systems.raising.fieldItems->items()
                   : nullptr,
      .npcs = &parts_.core.scene->field().npcs(),
      .itemTable = parts_.core.game.systems.raising.inventory != nullptr
                       ? &parts_.core.game.systems.raising.inventory->items()
                       : nullptr,
      .mapId = field.terrain().mapId(),
      .mapSerial = parts_.core.scene->queries().mapSerial(),
      .settled = !field.terrain().mapId().empty() && !field.transition().mapChangePending(),
      .mapEdits = std::exchange(parts_.coop.coopMapEdits, {}),
      .shared = {},
      .claim = parts_.coop.coopGuest ? &parts_.field.fieldItemsScreen.claim() : nullptr,
      .piles = parts_.core.game.systems.raising.poop != nullptr
                   ? parts_.core.game.systems.raising.poop->store().piles()
                   : nullptr,
      .random = &parts_.core.game.session->random(),
      .pileShare = parts_.coop.coopGuest ? &parts_.scenes.fieldPoop.pileShare() : nullptr,
      .figures = &field.stage().figures(),
      .figuresMap = std::string{assets::figuresMapOf(parts_.core.scene->queries().map())},
      .figureStore = &parts_.core.game.systems.world.figures->store()};
  if (const session::StoryAdapter* story = parts_.core.game.systems.world.story; story != nullptr) {
    view.shared = [story](const game::coop::WorldEdit& edit) {
      switch (edit.kind) {
      case game::coop::WorldEditKind::Trigger:
        return !story->coop().playerOwnTrigger(edit.key);
      case game::coop::WorldEditKind::Variable:
        return !story->coop().playerOwnVariable(edit.key);
      default:
        return true;
      }
    };
  }
  return view;
}

std::string PlayCoopWorld::trainingCourse() const {
  return parts_.menus.gymScreen.courseId();
}

void PlayCoopPresence::holdForCoopBattle(bool on) {
  if (on && !parts_.coop.coopBattleHold) {
    closeFieldBag(parts_.core.ui);
    parts_.field.awardScreen.putAway();
    parts_.core.scene->field().stage().ride().dismount();
    parts_.core.scene->parts().look.timeOfDayLight.matchClock();
  }
  parts_.coop.coopBattleHold = on;
}

void PlayCoopPresence::endEventOfGoneNpc() {
  if (parts_.core.game.systems.world.story != nullptr) {
    static_cast<void>(parts_.core.game.systems.world.story->npcs().endEventOfGoneNpc());
  }
}

std::optional<std::int32_t> PlayCoopPresence::eventNpc() const {
  return parts_.core.game.systems.world.story != nullptr
             ? parts_.core.game.systems.world.story->npcs().eventNpc()
             : std::nullopt;
}

} // namespace dwe::app
