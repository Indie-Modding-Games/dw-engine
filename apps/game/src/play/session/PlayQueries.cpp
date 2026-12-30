#include "play/session/PlayQueries.hpp"

#include <CardsAdapter.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <SessionFieldFacts.hpp>
#include <ShopJobAdapter.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string_view>

#include "Composition.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care/feeding/FeedScene.hpp"
#include "care/field/CareMenu.hpp"
#include "care/field/FieldPoop.hpp"
#include "care/field/FieldToilet.hpp"
#include "chart_requirements.hpp"
#include "common.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "flow/options/NamingBox.hpp"
#include "flow/title/TitleScreen.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "partner/field/PraiseScoldCall.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "pause_box.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "player_menu_gate.hpp"
#include "save/machine/SaveMachine.hpp"
#include "session_start.hpp"
#include "shared_pause.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/scenes/StorySceneGlue.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "story_text_rows.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "tournament_bracket_screen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app::playing {

bool takesText(const PlayParts& parts) {
  const WorldMapTour* tour = parts.venues.worldMapScreen.stage().tour();
  return parts.menus.devMenu.takesText() ||
         (parts.scenes.namingBox != nullptr && parts.scenes.namingBox->isOpen()) ||
         (tour != nullptr && tour->panels().search.isOpen());
}

namespace {

// No screen, battle, map change nor talk is over the field.
bool fieldInFront(const PlayParts& parts) {
  const auto& story = parts.core.game.systems.world.story;
  return parts.flags.fieldWalks && !parts.scenes.battleScreen.active() &&
         !parts.core.scene->field().transition().mapChangePending() &&
         (story == nullptr || !parts.story.storyTextbox || !story->dialogue().view().open);
}

} // namespace

bool walksByPointer(const PlayParts& parts) {
  return parts.core.scene->field().actors().timing().playerFree() && fieldInFront(parts);
}

bool ridesByPointer(const PlayParts& parts) {
  const game::field::PlayStage& stage = parts.core.scene->field().stage();
  return stage.ride().riding() && !stage.holds().worldHeld() && fieldInFront(parts);
}

bool storyBusy(const PlayParts& parts) {
  const session::StoryAdapter* story = parts.core.game.systems.world.story;
  return story != nullptr && story->scriptRunning();
}

LocalScreens localScreens(const PlayParts& parts) {
  const ui::Ui& ui = parts.core.ui;
  // The DS format's panel holds the game's menus beside a field that runs on, the stick walking:
  // they do not stop it.
  return {.gameMenu = ui.isVisible(MenuDocument) && !parts.flags.panelPlay,
          .mainMenu = ui.isVisible(MainMenuDocument),
          .partnerMenu = ui.isVisible(PartnerMenuDocument) && !parts.flags.panelPlay,
          .pauseBox = ui.isVisible(PauseBoxDocument),
          .question = ui.isVisible(DialogDocument),
          .dialog = ui.isVisible(StoryTextboxDocument)};
}

bool localScreensBusy(const PlayParts& parts) {
  return app::localScreensBusy(playing::localScreens(parts));
}

bool localMenusOpen(const PlayParts& parts) {
  return app::localMenusOpen(playing::localScreens(parts));
}

// A battle in a shared world takes the player's screen: the game menu and the field's partner
// pages close, and do not come back after it.
void putAwayFieldMenus(PlayParts& parts) {
  if (parts.core.ui.isVisible(MenuDocument)) {
    parts.core.ui.hide(MenuDocument);
  }
  closeFieldBag(parts.core.ui);
}

bool paused(const PlayParts& parts) {
  LocalScreens open = playing::localScreens(parts);
  open.pauseBox = false;
  return localScreensHoldWorld(open, parts.coop.worldShared) || playing::screenStops(parts);
}

features::field::FieldClock fieldClock(const PlayParts& parts) {
  const LocalScreens open = playing::localScreens(parts);
  return features::field::fieldClockOf(
      {.gameMenu = localScreensHoldWorld(
           {.gameMenu = open.gameMenu, .partnerMenu = open.partnerMenu}, parts.coop.worldShared),
       .battle = parts.scenes.battleScreen.active() || parts.coop.coopBattleHold,
       .otherScreen = localScreensHoldWorld({.mainMenu = open.mainMenu, .pauseBox = open.pauseBox},
                                            parts.coop.worldShared) ||
                      playing::otherScreenStops(parts)});
}

bool screenStops(const PlayParts& parts) {
  return parts.scenes.battleScreen.active() || parts.coop.coopBattleHold ||
         playing::otherScreenStops(parts);
}

bool otherScreenStops(const PlayParts& parts) {
  return (parts.story.sleepScreen.active() && !parts.story.sleepScreen.fieldRuns()) ||
         parts.story.saveMachine.active() || parts.flags.toTitleAsked ||
         parts.story.evolutionScene.active() || parts.story.deathScene.active() ||
         playing::heldScreenOpen(parts) || parts.field.awardScreen.active() ||
         parts.venues.bracketScreen.playing() ||
         parts.scenes.storyScenes.tournament().introPlaying();
}

bool heldScreenOpen(const PlayParts& parts) {
  return parts.menus.shopScreen.active() || parts.menus.devMenu.isOpen() ||
         parts.menus.itemKeeperScreen.active() || parts.menus.discardScreen.active() ||
         parts.menus.jukeboxScreen.active() || parts.venues.tradeScreen.active() ||
         parts.core.composition.session().birdTransport().active() ||
         parts.venues.cardShopScreen.active() || parts.venues.cardMarketScreen.active() ||
         parts.venues.meritShopScreen.active() || parts.story.cardDuel.active() ||
         parts.venues.scheduleScreen.active() || parts.story.notebookPage.active() ||
         parts.venues.worldMapScreen.isOpen() || parts.core.ui.isVisible(CareMenuDocument);
}

float fadeLevel(const PlayParts& parts) {
  return std::max({parts.core.scene->field().transition().fadeLevel(),
                   parts.story.sleepScreen.fadeLevel(), parts.story.deathScene.fadeLevel(),
                   parts.scenes.storyScenes.tournament().fadeLevel()});
}

float speciesScale(const PlayParts& parts, std::string_view species) {
  return parts.core.species.scale(species);
}

// Not over a sleep, a battle, the save machine or a care scene, whose state a later save would not
// see whole.
bool safeForMenuEntry(const PlayParts& parts) {
  return !parts.story.sleepScreen.active() && !parts.scenes.battleScreen.active() &&
         !parts.story.saveMachine.active() && !parts.field.praiseScold.active() &&
         !parts.scenes.feedScene.active() && !parts.scenes.fieldToilet.active() &&
         !parts.scenes.fieldPoop.active();
}

std::string_view busyWith(const PlayParts& parts) {
  const game::field::Field& field = parts.core.scene->field();
  if (parts.scenes.battleScreen.active() || parts.coop.coopBattleHold) {
    return "battle";
  }
  if (parts.story.evolutionScene.active()) {
    return "evolution";
  }
  if (parts.story.deathScene.active()) {
    return "death";
  }
  if (parts.story.sleepScreen.active()) {
    return "sleep";
  }
  if (parts.menus.gymScreen.active()) {
    return "gym";
  }
  if (parts.field.fishingScreen.active()) {
    return "fishing";
  }
  if (parts.menus.shopScreen.active()) {
    return "shop";
  }
  if (parts.story.saveMachine.active()) {
    return "save_machine";
  }
  if (parts.scenes.feedScene.active() || parts.scenes.fieldToilet.active() ||
      parts.scenes.fieldPoop.active() || field.stage().holds().heldForCare()) {
    return "care_scene";
  }
  if (parts.field.fieldItemsScreen.active()) {
    return "field_item";
  }
  if (parts.field.awardScreen.active()) {
    return "award";
  }
  if (field.transition().mapChangePending() || field.transition().fadeLevel() > 0.0F) {
    return "map_change";
  }
  const session::StoryAdapter* story = parts.core.game.systems.world.story;
  if (field.stage().holds().heldByScript() || (story != nullptr && story->scriptRunning())) {
    return "script";
  }
  return {};
}

bool fadeProtected(const PlayParts& parts) {
  return parts.core.scene->field().transition().fadeProtected() || playing::fadeLevel(parts) > 0.0F;
}

std::string_view menuShutBy(const PlayParts& parts) {
  const game::field::Field& field = parts.core.scene->field();
  const auto& story = parts.core.game.systems.world.story;
  const std::string_view shutBy = playerMenuShutBy({
      .playerWalks = field.actors().timing().playerFree(),
      .scriptRuns =
          field.stage().holds().heldByScript() || (story != nullptr && story->scriptRunning()),
      .fadeProtected = playing::fadeProtected(parts),
      .dialogueShown =
          story != nullptr && parts.story.storyTextbox && story->dialogue().view().open,
      .busyWith = playing::busyWith(parts),
  });
  return shutBy;
}

} // namespace dwe::app::playing
