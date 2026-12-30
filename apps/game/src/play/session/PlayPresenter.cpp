#include "play/session/PlayPresenter.hpp"

#include <BattleAdapter.hpp>
#include <BattleCombatant.hpp>
#include <CardsAdapter.hpp>
#include <CoreLog.hpp>
#include <DigimonTable.hpp>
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
#include <Ui.hpp>
#include <WorldWeather.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Composition.hpp"
#include "FieldClaims.hpp"
#include "autotest/Autotest.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care/feeding/FeedScene.hpp"
#include "care/field/CareToasts.hpp"
#include "care/field/FieldPoop.hpp"
#include "care/field/FieldToilet.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "evolving_bubble.hpp"
#include "field_care.hpp"
#include "field_hud.hpp"
#include "field_numbers.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "frame_stats.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "minimap_setting.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/field/PraiseScoldCall.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "partner_events.hpp"
#include "partner_set_command.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayAmbience.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlaySettings.hpp"
#include "rule_options.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "tournament/medals/AwardScreen.hpp"
#include "tournament_bracket_screen.hpp"
#include "weather_ambience.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

namespace {

// Frames left out of the steady frame times after a map change: the new map's textures upload in
// the next frames.
constexpr int MapChangeSettleFrames = 5;
// Where the partner's need bubble settles in the window; nothing off the map's camera.
std::optional<screens::WindowFraction> partnerBubbleOf(const FieldFeature& scene,
                                                       const assets::DigimonTable* species,
                                                       std::string_view partnerSpecies,
                                                       float fieldScale) {
  const assets::DigimonRow* row = species != nullptr ? species->find(partnerSpecies) : nullptr;
  glm::vec3 bubble = scene.field().actors().partner().state().position;
  // renderConditionBubble: translateConditionFXToEntity's x and z.
  if (const std::optional<glm::vec3> condition =
          scene.parts().overlays.fx.partnerConditionPoint()) {
    bubble.x = condition->x;
    bubble.z = condition->z;
  }
  bubble.y += row != nullptr ? partnerBubbleLift(static_cast<float>(row->height), fieldScale)
                             : PartnerBubbleRise;
  const std::optional<glm::vec2> fraction = scene.parts().view.camera.worldToWindowFraction(bubble);
  if (!fraction) {
    return std::nullopt;
  }
  return screens::WindowFraction{.x = fraction->x, .y = fraction->y};
}

ui::MinimapMarker markerOf(const game::field::CharacterState& character) {
  return {.x = character.position.x,
          .z = character.position.z,
          .facingX = std::sin(character.yaw),
          .facingZ = std::cos(character.yaw)};
}

} // namespace

void PlayPresenter::update(SessionCommands& commands, Autotest* autotest, FrameStats& stats,
                           double frameSeconds, float alpha) {
  session::GameSession& session = *parts_.core.game.session;
  // The options that change the rules follow the ruleset through a reload or a tuned value.
  parts_.rules.ruleOptions.keep(session.rules().store());
  const assets::DigimonTable* species = parts_.core.species.table();
  // What the script warps' guards read (bag, money, stats, conditions) may change only on these
  // events; the field decides its cells again once after them (docs/reference/field.md), not
  // every frame.
  bool guardFactsChanged = std::exchange(parts_.flags.guardFactsChanged, false);
  guardFactsChanged = console_.apply(commands, autotest, species) || guardFactsChanged;
  devMenu_.update();
  if (parts_.core.scene->queries().mapSerial() != parts_.flags.mapSerial) {
    enterMap(autotest, stats);
  }
  const game::field::Field& field = parts_.core.scene->field();
  parts_.core.ui.setMinimapMarkers(
      markerOf(field.actors().host().state()), markerOf(field.actors().partner().state()),
      playing::minimapEnemyMarkers(parts_), playing::minimapItemMarkers(parts_));
  playing::publishMinimapMarks(parts_, frameSeconds);
  const ScreensIdle idle = updateScreens(frameSeconds);
  guardFactsChanged = idle.guardFactsChanged || guardFactsChanged;
  showItemEffects();
  guardFactsChanged = followPartnerEvents() || guardFactsChanged;
  if (guardFactsChanged) {
    parts_.core.scene->field().triggers().warps().refresh();
    if (!std::ranges::equal(parts_.core.scene->field().triggers().warps().stepExits(),
                            parts_.hud.minimapStepExits)) {
      playing::refreshMinimap(parts_);
    }
  }
  publishHud(idle.field, species);
  advanceField(frameSeconds, alpha);
}

void PlayPresenter::enterMap(Autotest* autotest, FrameStats& stats) {
  parts_.flags.mapSerial = parts_.core.scene->queries().mapSerial();
  parts_.core.scene->parts().maps.booths.show();
  if (parts_.field.fieldCare != nullptr) {
    parts_.field.fieldCare->setResidents(recruitedResidents());
    parts_.field.fieldCare->enterMap(*parts_.core.scene);
  }
  playing::refreshMinimap(parts_);
  parts_.field.fishingScreen.enterMap(*parts_.core.scene,
                                      parts_.core.scene->field().terrain().mapId());
  if (const auto& change = parts_.core.scene->queries().lastMapChange();
      change && autotest != nullptr) {
    autotest->mapChanged(*change);
  }
  stats.skipNext(MapChangeSettleFrames);
}

std::vector<std::int32_t> PlayPresenter::recruitedResidents() const {
  std::vector<std::int32_t> residents;
  if (parts_.core.game.systems.world.city == nullptr) {
    return residents;
  }
  for (const game::story::CityResident& resident :
       parts_.core.game.systems.world.city->residents()) {
    if (resident.recruited) {
      residents.push_back(resident.species);
    }
  }
  return residents;
}

PlayPresenter::ScreensIdle PlayPresenter::updateScreens(double frameSeconds) {
  const game::field::Field& field = parts_.core.scene->field();
  parts_.hud.partnerMenu.setBagContext(parts_.scenes.battleScreen.active() ||
                                               parts_.coop.coopBattleHold
                                           ? game::inventory::UseContext::Battle
                                           : game::inventory::UseContext::Field);
  parts_.hud.partnerMenu.update();
  parts_.menus.collectionViews.update();
  parts_.menus.calendarPage.update();
  parts_.story.notebookPage.update();
  parts_.hud.chartRequirements.update(*parts_.core.game.session);
  parts_.menus.shopScreen.update();
  parts_.menus.itemKeeperScreen.update();
  // tamer.c: the menu opens with no script, no fade and no text box; the field has no scripts or
  // text boxes yet.
  const bool fieldIdle =
      !parts_.scenes.battleScreen.active() && !parts_.menus.gymScreen.active() &&
      !parts_.field.fishingScreen.active() && !parts_.story.evolutionScene.active() &&
      !parts_.story.deathScene.active() && !parts_.scenes.feedScene.active() &&
      !parts_.scenes.fieldToilet.active() && !parts_.scenes.fieldPoop.active() &&
      !field.transition().mapChangePending() && field.transition().fadeLevel() == 0.0F;
  const bool scriptHolds = field.stage().holds().heldByScript() || playing::storyBusy(parts_);
  const bool partnerFree =
      FieldClaims{.scene = !fieldIdle, .script = scriptHolds}.partnerSceneMayStart();
  parts_.story.sleepScreen.update(partnerFree);
  parts_.menus.gymScreen.update();
  parts_.field.praiseScold.update(partnerFree);
  parts_.scenes.feedScene.update(partnerFree);
  parts_.field.fishingScreen.update(fieldIdle);
  // tamer.c: checkMapInteraction and the partner's normal state wait while an item's notice holds
  // the player.
  const bool playerIdle =
      partnerFree && !playing::paused(parts_) && !parts_.field.fieldItemsScreen.active();
  const bool toiletChanged = playerIdle && parts_.scenes.fieldToilet.checkCell();
  // partner_impl.c: createPoopPile, tickPoopDetection: the piles the partner left, and the one a
  // partner that eats piles finds; not once the toilet cell sent the partner off this frame (state
  // 6: tickPoopDetection runs only in the normal state).
  if (playerIdle && !parts_.scenes.fieldToilet.active()) {
    parts_.scenes.fieldPoop.update();
  }
  continueGymBatch(playerIdle, frameSeconds);
  return {.field = fieldIdle, .guardFactsChanged = toiletChanged};
}

// Batch training (gym_batch.hpp): the next session of a batch waits until nothing holds the
// field and the player saw to the partner's needs; a sulking, injured or sick partner ends it.
void PlayPresenter::continueGymBatch(bool playerIdle, double frameSeconds) {
  parts_.menus.gymScreen.continueBatch(
      {.fieldIdle = playerIdle && !parts_.scenes.fieldToilet.active() &&
                    !parts_.scenes.fieldPoop.active() && !parts_.field.praiseScold.active() &&
                    !parts_.scenes.feedScene.active() && !parts_.story.sleepScreen.active() &&
                    !parts_.field.awardScreen.active(),
       .conditions = parts_.core.game.session->care().partnerView().conditions,
       .map = {},
       .player = {},
       .noticeShown = parts_.core.ui.setting(CareToastShownSetting) == ui::UiValue{true},
       .seconds = frameSeconds});
}

void PlayPresenter::showItemEffects() {
  const session::GameSession& session = *parts_.core.game.session;
  // item.c: handleChips: the auto pilot chip calls its map-head section if no script runs; the
  // story drops the request otherwise, and the chip is gone either way.
  if (const auto section =
          parts_.core.game.systems.raising.inventory->parts().partnerUse.takeScriptSection();
      section) {
    const auto outcome = parts_.core.game.systems.world.story->request(
        {.script = game::story::MapHeadScript, .section = static_cast<std::uint16_t>(*section)},
        game::story::StartTiming::NextFrame);
    core::logDebug("[port:items] handleChips (item.c:2260): section {} of the map-head script {}",
                   *section,
                   outcome == game::story::RequestOutcome::Accepted ? "asked for" : "dropped");
  }
  // particle.c: addHealingParticleEffect, from the item the partner just took in the field.
  const auto healing =
      parts_.core.game.systems.raising.inventory->parts().partnerUse.takeHealingParticles();
  if (!healing) {
    return;
  }
  const assets::DigimonRow* row =
      parts_.core.species.table() != nullptr
          ? parts_.core.species.table()->find(session.care().partnerView().species)
          : nullptr;
  const glm::vec3 feet = parts_.core.scene->field().actors().partner().state().position;
  const float size =
      playing::speciesScale(parts_, parts_.core.scene->parts().actors.speciesModels.drawnSpeciesOf(
                                        session.care().partnerView().species));
  const auto sized = [size](std::int32_t length) {
    return static_cast<std::int32_t>(static_cast<float>(length) * size);
  };
  // The original's axes: y and z point the other way.
  parts_.core.scene->parts().overlays.fx.fieldEffects().addHealing(
      {static_cast<std::int32_t>(feet.x), static_cast<std::int32_t>(-feet.y),
       static_cast<std::int32_t>(-feet.z)},
      row != nullptr ? sized(row->height) : 0, row != nullptr ? sized(row->radius) : 0,
      healing->ring);
}

bool PlayPresenter::followPartnerEvents() {
  session::GameSession& session = *parts_.core.game.session;
  BattleScreen& battle = parts_.scenes.battleScreen;
  const auto partnerEvents = session.care().takePartnerEvents();
  if (!battle.active()) {
    parts_.scenes.feedScene.cheer(partnerEvents);
  }
  if (fellSick(partnerEvents)) {
    parts_.field.awardScreen.noteSickness(partnerNameOf(session, parts_.core.species.table()));
  }
  showPartnerEvents(parts_.story.deathScene.take(parts_.story.evolutionScene.take(partnerEvents)),
                    session, *parts_.core.scene);
  parts_.field.walkAsRookie.update(parts_);
  const bool changed =
      !partnerEvents.empty() || (parts_.flags.battleRanLastFrame && !battle.active());
  if (parts_.flags.battleRanLastFrame != battle.active()) {
    parts_.core.ui.setSetting(BattleActiveSetting, battle.active());
  }
  // The battle draws its own numbers; the field's go with the field it leaves.
  if (battle.active() && parts_.field.fieldNumbers->active()) {
    parts_.field.fieldNumbers->clear();
  }
  parts_.flags.battleRanLastFrame = battle.active();
  if (parts_.flags.evolutionRanLastFrame != parts_.story.evolutionScene.active()) {
    parts_.flags.evolutionRanLastFrame = parts_.story.evolutionScene.active();
    parts_.core.ui.setSetting(EvolutionActiveSetting, parts_.flags.evolutionRanLastFrame);
  }
  return changed;
}

void PlayPresenter::publishHud(bool fieldIdle, const assets::DigimonTable* species) {
  const session::GameSession& session = *parts_.core.game.session;
  const game::field::Field& field = parts_.core.scene->field();
  // clock.c: renderGameClock slides the clock and the bars off the screen whenever game time stands
  // still: a script's scene or talk (script_interp.c: scriptPauseGame), a fade, a map change.
  // partner_impl.c: handleConditionBubble runs in the partner's normal state (partner.c:
  // partnerTickNormal), so a care scene shows no need bubble; and in its training state
  // (partnerSetState(10)), so a course shows it while game time stands still.
  const bool fieldRunning = !playing::paused(parts_) && field.actors().timing().gameTimeRan();
  parts_.flags.fieldRunning = fieldRunning;
  playing::publishMinimapAllowed(parts_, minimapSceneOf(fieldRunning));
  // A chest's notice stands the partner idle (tamer.c: tamerTickTakeChest, partnerSetState(0xb)):
  // out of its normal state, it has no butterfly and no bubble.
  const bool partnerHeld = field.stage().holds().heldForCare() ||
                           field.stage().holds().heldForItem() == game::field::ItemHold::Chest;
  playing::showButterfly(parts_, fieldIdle && !partnerHeld, session);
  // The evolving bubble hangs over the form the field still draws (the session evolved the partner
  // before the scene): bubble.c: addConditionBubble takes the height of the entity's type.
  const EvolutionScene& evolution = parts_.story.evolutionScene;
  const std::string& bubbleSpecies =
      evolution.active() ? evolution.drawnSpecies() : session.care().partnerView().species;
  parts_.hud.fieldHud.update(
      fieldRunning, fieldRunning || (!playing::paused(parts_) && parts_.menus.gymScreen.active()),
      partnerBubblePlaced(partnerHeld, evolution.active(),
                          parts_.coop.worldShared && playing::localMenusOpen(parts_))
          ? partnerBubbleOf(
                *parts_.core.scene, species, bubbleSpecies,
                playing::speciesScale(
                    parts_,
                    parts_.core.scene->parts().actors.speciesModels.drawnSpeciesOf(bubbleSpecies)))
          : std::nullopt,
      evolution.bubbleFrame());
  playing::publishShopJob(parts_);
  playing::publishDangerMarks(parts_, fieldRunning, species);
  playing::publishFarmBubble(parts_, fieldRunning);
  parts_.scenes.battleScreen.showIntro([&](const game::battle::Combatant& enemy, float lift) {
    return angerAnchorOf(*parts_.core.scene, species, enemy, lift);
  });
  showStoryTextbox(species);
}

MinimapScene PlayPresenter::minimapSceneOf(bool fieldRunning) const {
  return {.fieldRunning = fieldRunning,
          .battle = parts_.scenes.battleScreen.active(),
          .minigame = parts_.menus.gymScreen.active() || parts_.field.fishingScreen.active() ||
                      parts_.field.curlingScreen.active() ||
                      parts_.venues.scheduleScreen.active() ||
                      parts_.venues.bracketScreen.opened() || parts_.venues.matchScreen.shown() ||
                      parts_.story.evolutionScene.active() || parts_.story.deathScene.active() ||
                      parts_.story.endingScene.active()};
}

void PlayPresenter::showStoryTextbox(const assets::DigimonTable* species) {
  if (!parts_.story.storyTextbox) {
    return;
  }
  // script_common.c: openShop and openRecycleShop speak in the dialogue box itself
  // (showShopkeeperTextbox, box 0), so the choice that called routine 8 (the recycle shop's
  // "regular or recycled") leaves the screen as the shop opens.
  parts_.story.storyTextbox->cover(
      parts_.menus.shopScreen.active() || parts_.menus.jukeboxScreen.active() ||
      parts_.venues.scheduleScreen.active() || parts_.venues.tradeScreen.active() ||
      parts_.core.composition.session().birdTransport().active() ||
      parts_.venues.cardShopScreen.active() || parts_.venues.cardMarketScreen.active() ||
      parts_.venues.meritShopScreen.active() || parts_.story.cardDuel.active() ||
      parts_.story.notebookPage.active());
  parts_.story.storyTextbox->putAside(parts_.coop.coopBattleHold);
  parts_.story.storyTextbox->update(*parts_.core.scene, species);
}

void PlayPresenter::advanceField(double frameSeconds, float alpha) {
  session::GameSession& session = *parts_.core.game.session;
  parts_.scenes.fieldPoop.show();
  parts_.scenes.storyProps.advance(frameSeconds, playing::fieldClock(parts_));
  if (!playing::paused(parts_)) {
    parts_.scenes.bossArrival.advance(frameSeconds);
  }
  parts_.scenes.storyProps.show();
  parts_.scenes.bossArrival.show();
  parts_.field.fieldItemsScreen.show(*parts_.core.scene);
  if (parts_.field.fieldCare != nullptr) {
    parts_.field.fieldCare->show(
        *parts_.core.scene,
        fieldPromptsShown(playing::localScreens(parts_), parts_.flags.fieldRunning));
  }
  const game::partner::PartnerState& partner = session.partner().state();
  parts_.core.scene->parts().actors.partnerFollowLook.setPartnerMood(partner.conditions,
                                                                     partner.mood.happiness);
  parts_.core.scene->update(frameSeconds, alpha, playing::fieldClock(parts_));
  if (parts_.core.game.systems.world.climate != nullptr) {
    parts_.core.game.systems.world.climate->setSeasonal(
        parts_.core.scene->parts().look.weather.weatherRoll().seasonal);
  }
  parts_.venues.weatherAmbience->update(parts_.core.scene->parts().look.weather.weather(),
                                        frameSeconds,
                                        parts_.core.scene->parts().look.weather.weatherSeconds());
  const FieldWeatherState& weather = parts_.core.scene->parts().look.weatherState;
  parts_.venues.weatherAmbience->followCustom(weather.customShown, weather.customStrength);
  playing::updateAmbience(parts_, frameSeconds);
  // The season's name next to the day in the menu, when it changes.
  const auto season = parts_.core.scene->parts().look.seasons.season();
  const std::string_view seasonName =
      season ? game::weather::seasonName(*season) : std::string_view{};
  if (parts_.venues.seasonShown != seasonName) {
    parts_.venues.seasonShown = seasonName;
    parts_.core.ui.setSetting(SeasonNameSetting, std::string{seasonName});
  }
  playing::keepFieldSnapshot(parts_, frameSeconds);
  // Last, after every save this frame could write (the autosave, a command, the save machine).
  parts_.notices.saveIndicator->noteSkippedAutosaves(session.autosave().autosavesSkipped());
  if (session.field().takeMovedToFieldStart()) {
    parts_.notices.saveIndicator->noteMovedToFieldStart();
  }
  parts_.notices.saveIndicator->update(session.saves().savesWritten(), frameSeconds);
  playing::publishEvolutionNotice(parts_, frameSeconds);
}

} // namespace dwe::app
