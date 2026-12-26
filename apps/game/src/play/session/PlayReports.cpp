#include <Battle.hpp>
#include <BattleState.hpp>
#include <CoreError.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <Field.hpp>
#include <FieldFeature.hpp>
#include <FieldNpcs.hpp>
#include <FishingAdapter.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>
#include <SaveFile.hpp>
#include <SaveSlots.hpp>
#include <SceneComponents.hpp>
#include <ScreenSettings.hpp>
#include <StoryAdapter.hpp>
#include <StoryRunner.hpp>
#include <Ui.hpp>

#include <chrono>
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
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "bug_report.hpp"
#include "chart_requirements.hpp"
#include "common.hpp"
#include "coop/lobby/CoopGuestReturn.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "coop/world/CoopContacts.hpp"
#include "core/ui/Messages.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "play/session/PlayViews.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

namespace {

std::string valueText(const ui::UiValue& value) {
  return ui::valueText(value, {});
}

ReportPose characterPoseOf(const game::field::CharacterState& state) {
  return {.position = state.position, .yaw = state.yaw};
}

ReportNpc reportNpc(const FieldFeature& scene, entt::entity entity, const game::field::NpcTag& tag,
                    const scene::Transform& transform) {
  const auto& registry = scene.queries().world().registry();
  const game::field::FieldNpcs& npcs = scene.field().npcs();
  ReportNpc npc;
  npc.scriptId = tag.scriptId;
  npc.pose = {.position = transform.position, .yaw = transform.yaw};
  npc.held = npcs.scripts().heldOf(tag.scriptId).value_or(false);
  npc.scriptedAnimation = npcs.scripts().scriptedAnimationOf(tag.scriptId).value_or(0);
  npc.scripted = registry.all_of<game::field::ScriptedActor>(entity);
  if (const auto instance = npcs.roster().instanceOf(tag.scriptId);
      instance && *instance >= game::field::FirstNpcInstance) {
    npc.slot = *instance - game::field::FirstNpcInstance;
    if (const assets::MapNpc* record = npcs.roster().record(npc.slot)) {
      npc.species = std::to_string(record->typeId);
    }
  }
  if (const auto* model = registry.try_get<scene::ModelRef>(entity)) {
    npc.model = model->asset;
  }
  return npc;
}

std::vector<ReportNpc> reportNpcs(const FieldFeature& scene) {
  std::vector<ReportNpc> reported;
  const auto& registry = scene.queries().world().registry();
  for (const auto [entity, tag, transform] :
       registry.view<const game::field::NpcTag, const scene::Transform>().each()) {
    reported.push_back(reportNpc(scene, entity, tag, transform));
  }
  return reported;
}

ReportFighter reportFighter(const game::battle::Fighter& fighter) {
  ReportFighter reported;
  reported.species = fighter.combatant.species;
  reported.hp = fighter.hp;
  reported.maxHp = fighter.stats.maxHp;
  reported.mp = fighter.mp;
  reported.maxMp = fighter.stats.maxMp;
  reported.x = fighter.position.x;
  reported.z = fighter.position.z;
  return reported;
}

std::vector<ReportFighter> reportFighters(const BattleScreen& battleScreen,
                                          const FieldFeature& scene) {
  std::vector<ReportFighter> reported;
  const game::battle::Battle* battle = battleScreen.battle();
  if (battle == nullptr) {
    return reported;
  }
  const auto& fighters = battle->state().fighters;
  const auto enemyNpcs = battleScreen.enemyNpcs();
  const auto& records = scene.queries().map().npcs;
  for (std::size_t index = 0; index < fighters.size(); ++index) {
    ReportFighter fighter = reportFighter(fighters[index]);
    // The battle names its NPCs by slot; the report by script id, as the story does.
    if (index > 0 && index - 1 < enemyNpcs.size()) {
      const std::int32_t slot = enemyNpcs[index - 1];
      if (slot >= 0 && std::cmp_less(slot, records.size())) {
        fighter.npc = records[static_cast<std::size_t>(slot)].scriptId;
      }
    }
    reported.push_back(std::move(fighter));
  }
  return reported;
}

} // namespace

const game::fishing::Fishing* PlayReports::fishingWater() const {
  const session::FishingAdapter* adapter = parts_.core.game.systems.raising.fishing;
  return adapter != nullptr ? adapter->fishing() : nullptr;
}

BugReportState PlayReports::reportState() const {
  const session::GameSession& session = *parts_.core.game.session;
  const game::field::Field& field = parts_.core.scene->field();
  const ui::Ui& ui = parts_.core.ui;
  BugReportState state;
  state.map = field.terrain().mapId();
  const ruleset::GameTime time = session.clock().time();
  state.time = {.year = time.year, .day = time.day, .hour = time.hour, .minute = time.minute};
  const std::string_view busy = playing::busyWith(parts_);
  state.screen = busy.empty() || busy == "script" || busy == "map_change" ? "field" : busy;
  if (parts_.scenes.battleScreen.active() || parts_.coop.coopBattleHold) {
    state.battlePhase = valueText(ui.setting(BattlePhaseSetting));
  }
  session::StoryAdapter* story = parts_.core.game.systems.world.story;
  state.scriptRunning = story != nullptr && story->scriptRunning();
  if (story != nullptr && story->runner() != nullptr) {
    for (const game::story::SectionRef& section : story->runner()->sections().running()) {
      state.scriptSections.push_back(
          std::format("script {} section {}", section.script, section.section));
    }
  }
  state.heldByScript = field.stage().holds().heldByScript();
  state.heldForCare = field.stage().holds().heldForCare();
  state.dialogOpen =
      parts_.story.storyTextbox.has_value() && story != nullptr && story->dialogue().view().open;
  state.menuOpen = ui.isVisible(MenuDocument) || ui.isVisible(PartnerMenuDocument);
  state.mapChanging = field.transition().mapChangePending();
  state.player = characterPoseOf(field.actors().host().state());
  state.partner = characterPoseOf(field.actors().partner().state());
  state.npcs = reportNpcs(*parts_.core.scene);
  state.fighters = reportFighters(parts_.scenes.battleScreen, *parts_.core.scene);
  state.partnerStats.species = session.partner().state().species;
  for (const screens::ScreenSetting& setting : parts_.hud.partnerMenu.statusSettings()) {
    state.partnerStats.status.push_back({.name = setting.name, .value = valueText(setting.value)});
  }
  state.overlaps = field.actors().spacing().watch().episodes();
  return state;
}

std::optional<std::string> PlayReports::reportSave(ReportSave& save) const {
  const std::string_view busy = playing::busyWith(parts_);
  std::optional<game::save::SaveFile> file;
  if (busy.empty()) {
    if (auto now = parts_.core.game.session->saves().saveFile()) {
      file = std::move(*now);
      save = {.kind = ReportSaveKind::Now, .secondsAgo = 0.0, .reason = {}};
    } else {
      save.reason = now.error().message;
    }
  } else {
    save.reason = std::format("cannot save during: {}", busy);
  }
  if (!file && parts_.notices.fieldSnapshot) {
    file = *parts_.notices.fieldSnapshot;
    save.kind = ReportSaveKind::FieldSnapshot;
    save.secondsAgo = parts_.notices.snapshotSeconds;
  }
  if (!file) {
    save.kind = ReportSaveKind::None;
    if (save.reason.empty()) {
      save.reason = "no save of this game yet";
    }
    return std::nullopt;
  }
  auto text = game::save::writeSaveFile(*file);
  if (!text) {
    save = {.kind = ReportSaveKind::None, .secondsAgo = 0.0, .reason = text.error().message};
    return std::nullopt;
  }
  return std::move(*text);
}

void PlayReports::keepRecoveryPoint() const {
  session::GameSession& session = *parts_.core.game.session;
  if (!session.autosave().autosaveEnabled()) {
    return;
  }
  const auto from = std::chrono::steady_clock::now();
  std::optional<game::save::SaveFile> point = parts_.notices.fieldSnapshot;
  if (playing::busyWith(parts_).empty() && !session.autosave().savesWait()) {
    if (auto now = session.saves().saveFile()) {
      point = std::move(*now);
    }
  }
  if (!point) {
    return;
  }
  const auto written = session.saves().writeRecovery(std::move(*point));
  if (!written) {
    core::logError("{}", core::formatMessage(messages::RecoveryFailed, written.error().message));
  } else if (*written) {
    const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - from;
    core::logInfo("{}", core::formatMessage(messages::RecoveryKept,
                                            game::save::slotFileName(**written), took.count()));
  }
}

std::optional<game::save::SaveFile> PlayReports::coopGuestSave() const {
  if (!parts_.coop.coopGuest || !playing::busyWith(parts_).empty() ||
      parts_.core.game.session->autosave().savesWait()) {
    return std::nullopt;
  }
  auto file = parts_.core.game.session->saves().saveFile();
  if (!file) {
    return std::nullopt;
  }
  return std::move(*file);
}

std::optional<CoopReturnNote> PlayReports::takeCoopReturnNote() {
  const auto section = parts_.core.game.session->saves().takeUnreadSection(CoopReturnSection);
  if (!section) {
    return std::nullopt;
  }
  return coopReturnNoteOf(*section);
}

} // namespace dwe::app
