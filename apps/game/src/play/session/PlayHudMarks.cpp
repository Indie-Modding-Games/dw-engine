#include "play/session/PlayHudMarks.hpp"

#include <BagView.hpp>
#include <BattleAdapter.hpp>
#include <BattleCombatant.hpp>
#include <CardsAdapter.hpp>
#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <MapDocument.hpp>
#include <MapVisits.hpp>
#include <PartnerStatusView.hpp>
#include <ScreenSettings.hpp>
#include <SessionFieldFacts.hpp>
#include <ShopJobAdapter.hpp>
#include <ShopJobBar.hpp>
#include <ShopJobRulesPanel.hpp>
#include <StoryAdapter.hpp>
#include <StoryGameOrders.hpp>
#include <StoryScenes.hpp>
#include <Ui.hpp>
#include <UiMinimap.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Composition.hpp"
#include "MinimapMarks.hpp"
#include "MinimapPicture.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "care/field/FarmBubble.hpp"
#include "chart_requirements.hpp"
#include "condition_point.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "core/settings/UserSettings.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "danger_alert.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "evolution_notice.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "minimap_enemies.hpp"
#include "minimap_items.hpp"
#include "minimap_setting.hpp"
#include "partner_set_command.hpp"
#include "play/BattleStart.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "save_indicator.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "story_set_command.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app::playing {

namespace {

// The danger alert's mark hangs this far over the top of the wild one's species height.
constexpr float DangerMarkLift = 30.0F;

// The farm bubble hangs this high over the farmer's feet: his three forms on the farm maps stand
// 230 to 270 tall.
constexpr float FarmBubbleLift = 280.0F;

// How often the minimap looks for the ways out and for people to mark, in seconds, and the height
// over somebody's feet that has to be in the window.
constexpr double MarksLookSeconds = 0.25;
constexpr float PersonMiddle = 80.0F;

// How often a free field's snapshot is taken again, in real seconds.
constexpr double SnapshotSeconds = 5.0;

// The script of the map the story runs, if any.
std::optional<std::uint16_t> storyMapScript(const PlayParts& parts) {
  session::StoryAdapter* story = parts.core.game.systems.world.story;
  const game::story::StoryRunner* runner = story != nullptr ? story->runner() : nullptr;
  return runner != nullptr ? runner->map().script() : std::nullopt;
}

// Where a mark `lift` units over the NPC of `slot` hangs in the window; nothing when it is not on
// the map or off the camera.
std::optional<screens::WindowFraction> npcMarkPoint(const FieldFeature& fieldScene,
                                                    std::size_t slot, float lift) {
  std::optional<glm::vec3> at = fieldScene.field().npcs().roster().positionAt(slot);
  if (!at) {
    return std::nullopt;
  }
  at->y += lift;
  const std::optional<glm::vec2> fraction =
      fieldScene.parts().view.camera.worldToWindowFraction(*at);
  if (!fraction) {
    return std::nullopt;
  }
  return screens::WindowFraction{.x = fraction->x, .y = fraction->y};
}

screens::ItemIconView meatIcon(const PlayParts& parts) {
  const session::InventoryAdapter* inventory = parts.core.game.systems.raising.inventory;
  const assets::ItemEntry* meat =
      inventory != nullptr ? inventory->items().findByOriginalIndex(FarmMeatItem) : nullptr;
  return meat != nullptr ? screens::itemIconOf(*meat).value_or(screens::ItemIconView{})
                         : screens::ItemIconView{};
}

} // namespace

void publishEvolutionNotice(PlayParts& parts, double frameSeconds) {
  const ruleset::GameTime now = parts.core.game.session->clock().time();
  const std::int64_t day = (static_cast<std::int64_t>(now.year) * 1000) + now.day;
  const std::int64_t hour = (day * ruleset::HoursPerDay) + now.hour;
  if (parts.rules.evolutionTimerInfo && parts.flags.fieldRunning &&
      parts.notices.lifeCheckedHour != hour) {
    parts.notices.lifeCheckedHour = hour;
    parts.notices.lifeShort = playing::partnerLifeShort(parts);
  }
  parts.notices.lifeWarning.update(parts.rules.evolutionTimerInfo, parts.notices.lifeShort, day,
                                   parts.flags.fieldRunning, frameSeconds);
  std::int32_t stage = 0;
  if (const auto form = parts.story.evolutionScene.shownNewForm(); form) {
    const assets::DigimonTable* table = parts.core.species.table();
    const assets::DigimonRow* row = table != nullptr ? table->find(*form) : nullptr;
    stage = row != nullptr ? row->level : 0;
  }
  parts.notices.evolutionNotice->update(
      parts.story.evolutionScene.cancelPrompt(),
      parts.flags.fieldRunning && parts.notices.lifeWarning.shown(), stage);
}

bool partnerLifeShort(const PlayParts& parts) {
  const session::GameSession& session = *parts.core.game.session;
  const session::PartnerView view = session.care().partnerView();
  if (!view.alive) {
    return false;
  }
  std::optional<std::int32_t> check;
  if (const auto* evolution =
          parts.core.game.systems.raising.evolution != nullptr
              ? parts.core.game.systems.raising.evolution->parts().catalog.evolution()
              : nullptr;
      evolution != nullptr) {
    if (const auto form = evolution->tables().find(session.partner().state().species)) {
      check = evolution->checkHoursFor(*form);
    }
  }
  return screens::lifeIsShort(view.lifetimeHoursLeft,
                              screens::evolutionHoursLeft(view.record.evolutionHours, check));
}

// The shop job's bar (ShopJobBar.hpp): the customer count and the tally, published when they
// change.
std::vector<ui::MinimapMarker> minimapEnemyMarkers(PlayParts& parts) {
  if (!parts.hud.minimapEnemies || parts.core.scene == nullptr) {
    return {};
  }
  const std::set<std::int32_t>& fighting =
      parts.hud.minimapEnemies->sectionsOf(storyMapScript(parts));
  const game::field::FieldNpcs& npcs = parts.core.scene->field().npcs();
  return minimapEnemies(parts.hud.minimapEnemiesShown, parts.core.scene->queries().map().npcs,
                        fighting,
                        [&](std::int32_t scriptId) { return npcs.roster().positionOf(scriptId); });
}

void publishDangerMarks(PlayParts& parts, bool fieldRunning, const assets::DigimonTable* species) {
  DangerMarks marks{};
  if (parts.hud.minimapEnemies && parts.core.scene != nullptr && fieldRunning &&
      parts.core.game.session->playing() &&
      parts.core.userSettings.hud.dangerAlert.value_or(true)) {
    const std::set<std::int32_t>& wild =
        parts.hud.minimapEnemies->wildSectionsOf(storyMapScript(parts));
    const FieldFeature& fieldScene = *parts.core.scene;
    marks = dangerMarksOf(
        true, fieldScene.queries().map().npcs, wild,
        strengthOf(parts.core.game.session->care().partnerView()),
        [&](std::size_t slot, const assets::MapNpc& npc) -> std::optional<screens::WindowFraction> {
          const assets::DigimonRow* row =
              species != nullptr && npc.digimon ? species->find(*npc.digimon) : nullptr;
          return npcMarkPoint(fieldScene, slot,
                              (row != nullptr ? static_cast<float>(row->height) : 0.0F) +
                                  DangerMarkLift);
        });
  }
  if (parts.hud.publishedDanger == marks) {
    return;
  }
  screens::publish(parts.core.ui, settingsOf(marks), DangerRevisionSetting);
  parts.hud.publishedDanger = marks;
}

void publishFarmBubble(PlayParts& parts, bool fieldRunning) {
  FarmBubble bubble;
  session::StoryAdapter* story = parts.core.game.systems.world.story;
  if (parts.core.scene != nullptr && story != nullptr && fieldRunning && !story->scriptRunning() &&
      parts.core.game.session->playing() && parts.core.userSettings.qol.farmBubble.value_or(true) &&
      isFarmMap(parts.core.scene->field().terrain().mapId())) {
    const game::story::StoryState& state = story->state();
    const FarmHarvest harvest{
        .daysSinceMeat = state.variable(FarmDaysVariable).value_or(0),
        .talkedBefore = std::ranges::any_of(FarmFirstTalkTriggers, [&](std::int32_t trigger) {
          return state.trigger(trigger).value_or(false);
        })};
    bubble =
        farmBubbleOf(true, harvest, npcMarkPoint(*parts.core.scene, FarmerSlot, FarmBubbleLift));
    if (bubble.visible) {
      const screens::ItemIconView icon = meatIcon(parts);
      bubble.icon = icon.image;
      bubble.iconRect = icon.rect;
    }
  }
  screens::ScreenSettings settings = settingsOf(bubble);
  if (parts.hud.publishedFarm == settings) {
    return;
  }
  screens::publish(parts.core.ui, settings, FarmBubbleRevisionSetting);
  parts.hud.publishedFarm = std::move(settings);
}

void refreshMinimap(PlayParts& parts) {
  const std::span<const std::int32_t> stepExits =
      parts.core.scene->field().triggers().warps().stepExits();
  parts.hud.minimapStepExits.assign(stepExits.begin(), stepExits.end());
  const features::field::FieldQueries& field = parts.core.scene->queries();
  ui::MinimapGrid grid = ui::minimapGridOf(field.map(), stepExits);
  grid.picture = minimapPictureOf(field.smallPicture(), field.map(), grid);
  parts.core.ui.setMinimap(grid, field.mapNameKey());
  parts.hud.minimapMarks.people.enterMap();
  parts.hud.minimapMarks.doors.clear();
  parts.hud.minimapMarks.sinceLook = 0.0;
}

void publishMinimapMarks(PlayParts& parts, double frameSeconds) {
  auto& marks = parts.hud.minimapMarks;
  if (!parts.hud.minimapEnemies) {
    return;
  }
  const FieldFeature& scene = *parts.core.scene;
  const game::field::Field& field = scene.field();
  const glm::vec3 host = field.actors().host().state().position;
  const glm::vec2 player{host.x, host.z};
  std::vector<MinimapPerson> people;
  for (const game::field::NpcOnMap& npc : field.npcs().roster().all()) {
    if (const std::optional<glm::vec3> at = field.npcs().roster().positionAt(npc.slot)) {
      const std::optional<screens::WindowFraction> window =
          npcMarkPoint(scene, npc.slot, PersonMiddle);
      people.push_back({.slot = npc.slot,
                        .scriptId = npc.scriptId,
                        .at = {at->x, at->z},
                        .inWindow = window && window->x > 0.0F && window->x < 1.0F &&
                                    window->y > 0.0F && window->y < 1.0F});
    }
  }
  marks.sinceLook += frameSeconds;
  if (marks.sinceLook >= MarksLookSeconds) {
    marks.sinceLook = 0.0;
    const session::MapVisits* visits = parts.core.game.systems.world.mapVisits;
    marks.people.meet(people, player);
    marks.doors = minimapDoors(
        field.terrain().collision(),
        [&](std::int32_t trigger) { return game::field::triggerTargetOf(field, trigger); },
        [&](std::string_view map) { return visits != nullptr && visits->visited(map); });
  }
  std::vector<ui::MinimapMark> shown = doorMarks(marks.doors);
  shown.append_range(
      marks.people.marks(people, parts.hud.minimapEnemies->allOf(storyMapScript(parts))));
  if (shown != marks.shown) {
    parts.core.ui.setMinimapMarks(shown);
    marks.shown = std::move(shown);
  }
  const MinimapDoor* near = doorNear(marks.doors, player);
  std::string exitKey = near == nullptr ? std::string{} : scene.queries().nameKeyOf(near->target);
  if (exitKey == scene.queries().mapNameKey()) {
    exitKey.clear();
  }
  if (exitKey != marks.exitKey) {
    parts.core.ui.setSetting(MinimapExitSetting, exitKey);
    marks.exitKey = std::move(exitKey);
  }
}

std::vector<ui::MinimapMarker> minimapItemMarkers(const PlayParts& parts) {
  if (parts.core.scene == nullptr || parts.core.game.systems.raising.fieldItems == nullptr ||
      parts.core.game.systems.raising.inventory == nullptr) {
    return {};
  }
  // The ones the field draws (FieldItemsScreen::show): an item with an icon (ItemEntry::icon).
  const assets::ItemTable& table = parts.core.game.systems.raising.inventory->items();
  return minimapItems(parts.hud.minimapItemsShown,
                      parts.core.game.systems.raising.fieldItems->items().ground().slots(),
                      [&](assets::ItemHandle item) {
                        const assets::ItemEntry& entry = table.at(item);
                        return entry.icon().has_value();
                      });
}

void publishMinimapAllowed(PlayParts& parts, const MinimapScene& scene) {
  const bool allowed = minimapAllowed(scene);
  if (parts.hud.minimapAllowed != allowed) {
    parts.hud.minimapAllowed = allowed;
    parts.core.ui.setSetting(MinimapAllowedSetting, allowed);
  }
}

void publishShopJob(PlayParts& parts) {
  ShopJobFrame frame{.enabled = parts.core.userSettings.hud.shopJobBar.value_or(true),
                     .map = parts.core.scene->field().terrain().mapId()};
  session::StoryAdapter* story = parts.core.game.systems.world.story;
  if (story != nullptr && parts.core.game.systems.world.scenes != nullptr) {
    if (const auto& job = parts.core.game.systems.world.scenes->rules().shopJob; job.has_value()) {
      frame.customer =
          story->state().variable(static_cast<std::int32_t>(job->customersVariable)).value_or(0);
      frame.tally = story->shopTally();
    }
  }
  // The line's perfect score, kept through the job's ending (the bonus closes the line) until the
  // bar hides.
  const session::ShopJobAdapter* job = parts.core.game.systems.services.shopJob;
  const bool improved = job != nullptr && job->improved();
  if (improved && job->lineup() != nullptr) {
    parts.hud.shopJobTop = job->lineup()->perfectScore;
  } else if (!improved || (parts.hud.publishedShopJob && !parts.hud.publishedShopJob->shown)) {
    parts.hud.shopJobTop.reset();
  }
  if (parts.hud.shopJobTop) {
    frame.improved = true;
    frame.perfectScore = *parts.hud.shopJobTop;
    if (!parts.hud.shopJobBonus) {
      parts.hud.shopJobBonus = parts.menus.shopJobRules.view();
    }
    frame.bonus = parts.hud.shopJobBonus->tiers.bonus;
    frame.bonusIcon = parts.hud.shopJobBonus->bonusIcon;
    frame.bonusIconRect = parts.hud.shopJobBonus->bonusIconRect;
  }
  const ShopJobBarView view = parts.hud.shopJobBar.update(frame);
  if (parts.hud.publishedShopJob == view) {
    return;
  }
  screens::publish(parts.core.ui, settingsOf(view), ShopJobRevisionSetting);
  parts.hud.publishedShopJob = view;
}

// partner_impl.c: handleConditionBubble: a partner whose only condition is sulking, in its normal
// state, has the butterfly instead of a bubble (setButterfly); a scene, a battle or any other
// condition takes it away (unsetButterfly from partnerTick, tamerTick, handlePraiseScold and
// handleConditionBubble). It flies round the point of CONDITION_FX_OFFSETS of the species.
void showButterfly(PlayParts& parts, bool partnerNormal, const session::GameSession& session) {
  FieldEffects& effects = parts.core.scene->parts().overlays.fx.fieldEffects();
  const game::partner::PartnerState& partner = session.partner().state();
  if (!partnerNormal || !partner.conditions.only(game::partner::Condition::Sulking)) {
    effects.unsetButterfly();
    return;
  }
  // translateConditionFXToEntity: the point of the species' original type (getOriginalType).
  const game::battle::EffectRules* originals =
      parts.core.game.systems.raising.battle != nullptr
          ? parts.core.game.systems.raising.battle->tables().effectRules()
          : nullptr;
  const assets::DigimonRow* row = parts.core.species.table() != nullptr
                                      ? conditionPointRow(*parts.core.species.table(), originals,
                                                          session.care().partnerView().species)
                                      : nullptr;
  if (row == nullptr || !row->conditionFx) {
    effects.unsetButterfly();
    parts.core.scene->parts().overlays.fx.setPartnerConditionPoint(std::nullopt);
    return;
  }
  const auto& offset = row->conditionFx->offset;
  parts.core.scene->parts().overlays.fx.setPartnerConditionPoint(
      std::pair{row->conditionFx->node,
                glm::vec3{static_cast<float>(offset[0]), static_cast<float>(offset[1]),
                          static_cast<float>(offset[2])}});
  effects.setButterfly();
}

void keepFieldSnapshot(PlayParts& parts, double frameSeconds) {
  parts.notices.snapshotSeconds += frameSeconds;
  if (parts.notices.fieldSnapshot && parts.notices.snapshotSeconds < SnapshotSeconds) {
    return;
  }
  if (!playing::busyWith(parts).empty() || parts.core.game.session->autosave().savesWait()) {
    return;
  }
  if (auto file = parts.core.game.session->saves().saveFile()) {
    parts.notices.fieldSnapshot = std::move(*file);
    parts.notices.snapshotSeconds = 0.0;
  }
}

} // namespace dwe::app::playing
