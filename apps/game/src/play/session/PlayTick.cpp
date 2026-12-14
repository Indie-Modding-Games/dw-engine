#include "play/session/PlayTick.hpp"

#include <CardsAdapter.hpp>
#include <CoopProtocol.hpp>
#include <CoreLog.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <SessionFieldFacts.hpp>
#include <ShopJobAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care/feeding/FeedScene.hpp"
#include "care/field/FieldPoop.hpp"
#include "care/field/FieldToilet.hpp"
#include "chart_requirements.hpp"
#include "common.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "field_care.hpp"
#include "field_numbers.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "gym_box_close.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "partner/field/PraiseScoldCall.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "player_commands.hpp"
#include "save/machine/SaveMachine.hpp"
#include "session_start.hpp"
#include "shared_pause.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/scenes/StorySceneGlue.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "tournament_bracket_screen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

void PlayTick::tick(const PlayerCommands& commands, std::span<const GuestFieldIntent> guests) {
  parts_.field.curlingCup.tick(*parts_.core.scene,
                               playing::walksByPointer(parts_) && !playing::storyBusy(parts_),
                               TickSeconds);
  parts_.flags.fieldWalks = false;
  parts_.flags.fieldTookConfirm = false;
  if (parts_.core.scene->parts().queries.stage().othersHidden !=
      parts_.field.curlingScreen.active()) {
    FieldStage stage = parts_.core.scene->parts().queries.stage();
    stage.othersHidden = parts_.field.curlingScreen.active();
    parts_.core.scene->setStage(stage);
  }
  // Only this tick's: co-op takes them right after it (takeCoopWorld).
  parts_.coop.coopMapEdits.clear();
  tickSystems(commands.field, commands.fishing, guests);
  if (parts_.coop.worldShared &&
      (parts_.scenes.battleScreen.active() || parts_.coop.coopBattleHold)) {
    playing::putAwayFieldMenus(parts_);
  }
  if (parts_.core.game.session->world().takeWorldJump()) {
    parts_.core.scene->parts().look.timeOfDayLight.matchClock();
  }
  tickWater();
  parts_.story.deathScript = deathHoldsWakeMap(
      parts_.story.deathScript, parts_.story.deathScene.active(), playing::storyBusy(parts_));
  // A tick that did not leave the player walking freely (a talk, a battle, a gym course, a screen)
  // drops the click's target, so the player does not walk on to it once he is let go.
  if (!playing::walksByPointer(parts_)) {
    parts_.core.scene->field().actors().host().dropMoveTarget();
  }
}

void PlayTick::tickWater() {
  // fish.c: FISH_init adds the water of a fishing map as one of the field's objects, after the
  // player's and the partner's; tickObjects runs them in that order every frame, under the pause
  // menu too (main.c: gameLoop, utils.c: pauseFrame), so the fish roll after the field. A battle
  // keeps it: BTL_battleTickFrame runs tickObjects after the fighters, and nothing removes the
  // water (measured: FISH_tickFishingWorld ticks while the battle loads; the original then hangs,
  // as the battle's code lands over the fishing's, a limit the game does not have). The water
  // skips the frames the partner evolves (FISH_tickFishingWorld, PARTNER_STATE 13).
  if (parts_.story.evolutionScene.active()) {
    parts_.field.fishingScreen.hideWater(*parts_.core.scene);
    return;
  }
  parts_.field.fishingScreen.tickWater(*parts_.core.scene, TickSeconds);
}

void PlayTick::tickSystems(const game::field::FieldInput& intent, const FishingButtons& fishing,
                           std::span<const GuestFieldIntent> guests) {
  if (tickBesideField()) {
    return;
  }
  // On the co-op host the world's clock runs on meanwhile (GameSession::tickHeldPlayer).
  session::GameSession& session = *parts_.core.game.session;
  if (careSceneHolds(session) || partnerSceneHolds(session)) {
    return;
  }
  parts_.core.scene->parts().view.camera.holdCamera(parts_.scenes.battleScreen.active());
  const LocalScreens open = playing::localScreens(parts_);
  if (parts_.scenes.battleScreen.active()) {
    // fade.c: a fade in the battle started under runs on with the drawing.
    parts_.core.scene->field().transition().fade().tick(static_cast<float>(TickSeconds));
    if (!localScreensHoldWorld({.gameMenu = open.gameMenu}, parts_.coop.worldShared)) {
      parts_.scenes.battleScreen.tick(TickSeconds);
    }
  } else if (!localScreensHoldWorld({.gameMenu = open.gameMenu,
                                     .mainMenu = open.mainMenu,
                                     .partnerMenu = open.partnerMenu},
                                    parts_.coop.worldShared)) {
    tickField(intent, fishing, guests, session);
  }
}

bool PlayTick::tickBesideField() {
  // Every tick starts with the characters where they stand: the screens below that run instead of
  // the field (a battle, the evolution, a sleep, the fishing, a menu) move them themselves or not
  // at all, and none is drawn sliding from where an older tick left it.
  parts_.core.scene->parts().battle.fighters.settleActors(TickSeconds);
  // The menus pause the field and the game time; a sleep or a battle runs instead of the field.
  parts_.story.sleepScreen.tick(TickSeconds);
  parts_.story.saveMachine.tick(TickSeconds);
  parts_.venues.bracketScreen.tick(TickSeconds);
  parts_.scenes.storyScenes.tournament().tick(TickSeconds, parts_.scenes.battleScreen,
                                              *parts_.core.scene);
  const auto& fieldRules = parts_.core.game.systems.raising.fieldItems->rules();
  parts_.story.sleepScreen.tickField(*parts_.core.scene, static_cast<float>(TickSeconds),
                                     fieldRules ? std::optional{fieldRules->sleepSound}
                                                : std::nullopt);
  // partner.c: partnerTickOverworld runs the partner's state: the care scenes below (praise and
  // scold 4 and 15, feeding 5, the toilet 6), the sleep (3), the evolution (13) and the death (8,
  // 14) each run instead of the field; the normal state (1) is the field's following, and the
  // condition bubble (10) the HUD's. A pile on the field (7) and eating one (9) are FieldPoop's.
  // The gym's last box still closes beside them (gym_box_close.hpp): a pile or an evolution right
  // after a session left its outline on screen until the scene ended.
  const PartnerSceneHolds holds{.sleep = parts_.story.sleepScreen.active(),
                                .pile = parts_.scenes.fieldPoop.active(),
                                .toilet = parts_.scenes.fieldToilet.active(),
                                .feed = parts_.scenes.feedScene.active(),
                                .praiseScold = parts_.field.praiseScold.active(),
                                .evolution = parts_.story.evolutionScene.active(),
                                .death = !parts_.scenes.battleScreen.active() &&
                                         parts_.story.deathScene.holdsField()};
  if (closesGymBoxBesideScene(parts_.menus.gymScreen.active(), holds)) {
    parts_.menus.gymScreen.tick(TickSeconds, {});
  }
  return parts_.story.sleepScreen.active() || parts_.venues.bracketScreen.playing() ||
         parts_.scenes.storyScenes.tournament().introPlaying();
}

bool PlayTick::careSceneHolds(session::GameSession& session) {
  if (playing::heldScreenOpen(parts_)) {
    session.world().tickHeldPlayer(TickSeconds);
    return true;
  }
  if (parts_.scenes.fieldPoop.active()) {
    parts_.flags.guardFactsChanged =
        parts_.scenes.fieldPoop.tick(static_cast<float>(TickSeconds)) ||
        parts_.flags.guardFactsChanged;
    session.world().tickHeldPlayer(TickSeconds);
    return true;
  }
  if (parts_.scenes.fieldToilet.active()) {
    parts_.flags.guardFactsChanged =
        parts_.scenes.fieldToilet.tick(static_cast<float>(TickSeconds)) ||
        parts_.flags.guardFactsChanged;
    session.world().tickHeldPlayer(TickSeconds);
    return true;
  }
  if (parts_.scenes.feedScene.active()) {
    parts_.flags.guardFactsChanged =
        parts_.scenes.feedScene.tick(static_cast<float>(TickSeconds)) ||
        parts_.flags.guardFactsChanged;
    session.world().tickHeldPlayer(TickSeconds);
    return true;
  }
  if (parts_.field.praiseScold.active()) {
    parts_.flags.guardFactsChanged =
        parts_.field.praiseScold.tick(*parts_.core.scene, static_cast<float>(TickSeconds),
                                      *parts_.core.game.systems.raising.fieldItems) ||
        parts_.flags.guardFactsChanged;
    session.world().tickHeldPlayer(TickSeconds);
    return true;
  }
  return false;
}

bool PlayTick::partnerSceneHolds(session::GameSession& session) {
  // partner.c: partnerTickEvolving stops the game time and holds the player for the scene.
  if (parts_.core.game.systems.raising.evolution != nullptr) {
    parts_.core.game.systems.raising.evolution->parts().hold.setHoldNaturalEvolutions(
        parts_.rules.holdToCancelEvolution && !parts_.coop.coopGame);
  }
  parts_.story.evolutionScene.tick(TickSeconds);
  if (parts_.story.evolutionScene.active()) {
    session.world().tickHeldPlayer(TickSeconds);
    return true;
  }
  // murd.c and dooa.c: a lost life's or a death's scene holds the field once a battle is over; one
  // the story asked for leaves it to the story's script.
  if (!parts_.scenes.battleScreen.active()) {
    parts_.story.deathScene.tick(TickSeconds);
    parts_.story.endingScene.tick(TickSeconds);
    if (parts_.story.deathScene.holdsField()) {
      return true;
    }
  }
  // A co-op guest's field holds while the host's battle runs; its fighters are drawn as the host
  // sends them (coop_battles.hpp).
  if (parts_.coop.coopBattleHold) {
    parts_.core.scene->parts().view.camera.holdCamera(true);
    parts_.core.scene->parts().battle.fighters.runFighters(TickSeconds);
    return true;
  }
  return false;
}

void PlayTick::tickField(const game::field::FieldInput& intent, const FishingButtons& fishing,
                         std::span<const GuestFieldIntent> guests, session::GameSession& session) {
  // The fishing runs instead of the field and the game time (clock.c: tickGameClock).
  if (parts_.field.fishingScreen.active()) {
    parts_.field.fishingScreen.tick(*parts_.core.scene, fishing, TickSeconds);
    session.world().tickHeldPlayer(TickSeconds);
    return;
  }
  // kar.c: the stones game runs instead of the field while the story waits on it. It starts on
  // the arrival at the rink, under the map's fade in, which runs on with the drawing (fade.c).
  if (parts_.field.curlingScreen.active()) {
    parts_.core.scene->field().transition().fade().tick(static_cast<float>(TickSeconds));
    parts_.field.curlingScreen.tick(*parts_.core.scene, TickSeconds);
    session.world().tickHeldPlayer(TickSeconds);
    return;
  }
  const game::field::FieldInput fieldIntent = takeConfirm(intent);
  // tamer.c: tamerTickWalkingState checks the medals and opens a due award notice while the
  // player walks freely; the notice stops the field and the game time until it is confirmed.
  const game::field::Field& field = parts_.core.scene->field();
  if (!field.transition().mapChangePending() && field.transition().fadeLevel() == 0.0F &&
      !parts_.menus.gymScreen.active() && !field.stage().holds().heldByScript() &&
      !parts_.core.game.systems.world.story->scriptRunning() &&
      !parts_.field.fieldItemsScreen.active()) {
    parts_.field.awardScreen.tick();
  }
  if (parts_.field.awardScreen.holdsField(
          parts_.core.scene->parts().coop.coopViews.movingCoopSelf())) {
    session.world().tickHeldPlayer(TickSeconds);
    return;
  }
  runField(intent, fieldIntent, guests, session);
}

game::field::FieldInput PlayTick::takeConfirm(const game::field::FieldInput& intent) {
  // tamer.c: checkMapInteraction talks and confirms on a cell only while no script runs
  // (IS_SCRIPT_PAUSED 1), so the press that closes a textbox never starts a talk again.
  game::field::FieldInput fieldIntent = intent;
  if (fieldIntent.confirm && parts_.core.game.systems.world.story != nullptr &&
      parts_.core.game.systems.world.story->scriptRunning()) {
    core::logDebug("[port:dialogue] checkMapInteraction (tamer.c:671): confirm ignored while a "
                   "script runs");
    fieldIntent.confirm = false;
  }
  // An item on the ground or a chest in reach takes the confirm; its notice holds the player
  // while the field runs on (Field::holdForItem).
  const game::field::Field& field = parts_.core.scene->field();
  if (!field.transition().mapChangePending() && field.transition().fadeLevel() == 0.0F &&
      parts_.field.fieldItemsScreen.tick(*parts_.core.scene, fieldIntent.confirm, TickSeconds,
                                         !field.stage().holds().heldByScript())) {
    parts_.flags.fieldTookConfirm = fieldIntent.confirm;
    fieldIntent.confirm = false;
  }
  if (parts_.field.fieldCare != nullptr && !field.transition().mapChangePending() &&
      field.transition().fadeLevel() == 0.0F &&
      parts_.field.fieldCare->tick(*parts_.core.scene, fieldIntent.confirm, TickSeconds,
                                   !field.stage().holds().heldByScript() &&
                                       !parts_.field.fieldItemsScreen.active() &&
                                       !parts_.scenes.fieldPoop.active() &&
                                       !parts_.core.game.systems.world.story->scriptRunning())) {
    parts_.flags.fieldTookConfirm = parts_.flags.fieldTookConfirm || fieldIntent.confirm;
    fieldIntent.confirm = false;
  }
  return fieldIntent;
}

void PlayTick::runField(const game::field::FieldInput& intent, game::field::FieldInput fieldIntent,
                        std::span<const GuestFieldIntent> guests, session::GameSession& session) {
  // A gym course takes the player's control; its buttons are the course's.
  if (parts_.menus.gymScreen.active()) {
    fieldIntent = {};
  }
  parts_.flags.fieldWalks = !parts_.menus.gymScreen.active();
  // Without a course it only closes the last one's stats box.
  parts_.menus.gymScreen.tick(TickSeconds, intent);
  parts_.core.scene->tick(fieldIntent, guests, static_cast<float>(TickSeconds));
  parts_.coop.coopContacts.run(parts_.core.scene->field(), *parts_.core.game.systems.world.story);
  parts_.story.storyLink->afterFieldTick();
  session.tick(TickSeconds);
  std::vector<game::coop::WorldEdit> mapEdits =
      applyStoryMapEdits(*parts_.core.scene, parts_.core.game.systems.world.storyOrders);
  if (parts_.coop.coopGame) {
    parts_.coop.coopMapEdits.insert(parts_.coop.coopMapEdits.end(), mapEdits.begin(),
                                    mapEdits.end());
  }
  if (parts_.core.game.systems.world.storyOrders != nullptr) {
    const std::vector<std::int32_t> damage =
        parts_.core.game.systems.world.storyOrders->takePartnerDamage();
    std::optional<screens::WindowFraction> feet;
    if (!damage.empty()) {
      if (const auto shown =
              parts_.core.scene->parts().battle.fighterViews.fighterFeetOnWindow(std::nullopt)) {
        feet = screens::WindowFraction{.x = shown->x, .y = shown->y};
      }
    }
    parts_.field.fieldNumbers->add(damage, feet);
  }
  parts_.field.fieldNumbers->tick(TickSeconds,
                                  parts_.core.scene->field().actors().timing().smoothMotion());
  parts_.core.scene->finishTick();
  // map.c: changeMap clears the last load's dropped items and chests as a map loads, the same
  // map's too (a script's warp back onto it), before its head script spawns this load's: none of
  // them is drawn over the new map's fade in, and a warp back does not pile them up.
  // The rare items (the option rare_items) roll there too, at the height the player stands.
  parts_.core.game.systems.raising.fieldItems->loadMap(
      parts_.core.scene->field().terrain().mapId(), parts_.core.scene->queries().mapSerial(),
      parts_.core.scene->field().actors().host().state().position.y,
      parts_.core.game.session->random());
  // After the map change: the story lock's message, if something closed was asked for
  // (StoryLockNoticed).
  parts_.story.storyLink->afterMapChange();
}

} // namespace dwe::app
