#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/map_document.hpp>
#include <dwe/assets/raise_table.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/field/npc_spawns.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/script/script_vm.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/evolution_adapter.hpp>
#include <dwe/session/field_facts.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/map_head_lines.hpp>
#include <dwe/session/map_visits.hpp>
#include <dwe/session/shop_job_adapter.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/session/story_game_orders.hpp>
#include <dwe/session/story_scenes.hpp>
#include <dwe/ui/ui.hpp>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Composition.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "battle_ground.hpp"
#include "boss_arrival_scene.hpp"
#include "chart_requirements.hpp"
#include "coop/trades/BulkTrades.hpp"
#include "curling/match/CurlingScreen.hpp"
#include "dev/tools/DevMenuScreen.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "field/FieldFeature.hpp"
#include "field_care.hpp"
#include "field_story_props.hpp"
#include "fishing/fishing/FishingScreen.hpp"
#include "flow/options/NamingBox.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "inventory/field_items/ItemKeeperScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "play/BattleStart.hpp"
#include "play/PlayRoutes.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayChoices.hpp"
#include "play/session/PlayContext.hpp"
#include "play/session/PlayHudMarks.hpp"
#include "play/session/PlayInputApi.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "player_commands.hpp"
#include "session_start.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "shop/shops/ShopScreen.hpp"
#include "shop_job/job/ShopJobRulesPanel.hpp"
#include "shop_job_bar.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/scenes/StorySceneGlue.hpp"
#include "story/text/StoryTextbox.hpp"
#include "story_map_edits.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"
#include "world_map_screen.hpp"

namespace dwe::app {

namespace {

// Whether the species' own model has a walk (anim_02): a map character's copy has one, a story
// scene's has only the scene's clips.
bool walksOnItsOwn(const assets::VirtualFileSystem& files, std::string_view species) {
  const auto id = assets::AssetId::parse(assets::speciesContractId(species));
  if (!id) {
    return false;
  }
  const auto bytes = files.read(*id);
  if (!bytes) {
    return false;
  }
  const auto contract =
      core::parseYaml({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  const core::YamlNode* animations = contract ? contract->find("animations") : nullptr;
  return animations != nullptr && animations->isSequence() &&
         std::ranges::any_of(animations->items(), [](const core::YamlNode& node) {
           return node.isScalar() && node.text() == "anim_02";
         });
}

} // namespace

void PlayInputs::type(std::string_view text, bool enter) {
  if (parts_.scenes.namingBox != nullptr) {
    parts_.scenes.namingBox->type(text, enter);
  }
}

void PlayInputs::pressStory(const PlayerCommands& commands, const input::InputState& pointerInput) {
  const StoryButtons& story = commands.story;
  parts_.story.evolutionScene.holdCancel(story.cancelDown);
  // Skip the evolution (an engine improvement): confirm or cancel ends its scene; a scene the hold
  // can still stop keeps cancel for it.
  const bool skipPressed =
      story.confirmPressed || (story.cancelPressed && !parts_.story.evolutionScene.stoppable());
  if (parts_.rules.skipEvolution && parts_.story.evolutionScene.active() && skipPressed) {
    parts_.story.evolutionScene.skip();
    return;
  }
  if (parts_.menus.gymScreen.active()) {
    parts_.menus.gymScreen.pressCancel(story.menuPressed, story.menuDown || story.cancelPressed);
  }
  if (parts_.scenes.storyScenes.pressNaming(pointerInput)) {
    return;
  }
  if (parts_.story.storyTextbox && !parts_.coop.coopBattleHold) {
    parts_.story.storyTextbox->press(story, pointerInput);
  }
}

void PlayInputs::toggleDevMenu() {
  if (parts_.menus.devMenu.isOpen()) {
    parts_.menus.devMenu.close();
    return;
  }
  if (parts_.core.context.ui->hasModal() || playing::screenStops(parts_)) {
    return;
  }
  DevMenuLists lists;
  const assets::ItemTable& items = parts_.core.game.systems.inventory->items();
  const screens::NameKeys names{parts_.core.species.table(), &items, nullptr};
  for (const assets::ItemEntry& entry : items.entries()) {
    lists.items.push_back({.id = entry.id, .nameKey = names.item(items.handleOf(entry))});
  }
  // Every species with a model: the forms the partner can evolve into (the virus, item and event
  // forms and a ruleset's Mega step too) and the enemies' and characters', which borrow the rows
  // they lack (EvolutionTables::cheatReference, the species table's borrowed care).
  const std::vector<std::string> forms = parts_.core.game.systems.evolution->cheatTargets();
  const auto nameKey = [&](std::string_view form) { return names.species(form); };
  if (parts_.core.species.table() != nullptr && parts_.core.context.files != nullptr) {
    lists.species =
        devMenuSpecies(forms, *parts_.core.species.table(), nameKey, [&](std::string_view form) {
          return walksOnItsOwn(*parts_.core.context.files, form);
        });
  } else {
    for (const std::string& form : forms) {
      lists.species.push_back({.id = form, .nameKey = nameKey(form)});
    }
  }
  if (const session::MapVisits* visits = parts_.core.game.systems.mapVisits; visits != nullptr) {
    for (const std::string& map : visits->maps()) {
      lists.maps.push_back({.id = map, .nameKey = parts_.core.scene->queries().nameKeyOf(map)});
    }
  }
  parts_.menus.devMenu.open(lists);
}

void PlayInputs::openWorldMap() {
  static const std::set<std::string, std::less<>> None;
  const session::MapVisits* visits = parts_.core.game.systems.mapVisits;
  parts_.venues.worldMapScreen.open(*parts_.core.scene, visits != nullptr ? visits->maps() : None);
}

void PlayInputs::pressWorldMap(const input::InputState& input, bool canOpen) {
  const ui::UiValue enabled = parts_.core.context.ui->setting(WorldMapSetting);
  const WorldMapKeyStep step = worldMapKeyStep({
      .mapPressed = input.wasPressed(WorldMapAction),
      .cancelPressed = false,
      .open = parts_.venues.worldMapScreen.isOpen(),
      .canOpen = canOpen && !playing::paused(parts_) && playing::menuShutBy(parts_).empty() &&
                 playing::walksByPointer(parts_),
      .enabled = !std::holds_alternative<bool>(enabled) || std::get<bool>(enabled),
  });
  if (step == WorldMapKeyStep::Open) {
    openWorldMap();
  } else if (step == WorldMapKeyStep::Close) {
    parts_.venues.worldMapScreen.close();
  }
}

void PlayInputs::pressItemKeeper(const input::InputState& input) {
  // The shop job's rules (shop_job/job/ShopJobRulesPanel.hpp): help while the job's bar shows, over
  // the field or the counter, never over another menu.
  const bool jobRuns =
      parts_.hud.publishedShopJob.has_value() && parts_.hud.publishedShopJob->shown;
  parts_.menus.shopJobRules.press(
      input.wasPressed(HelpAction), input.wasPressed(SettingsAction),
      jobRuns && (parts_.menus.shopHaggleScreen.open() || !parts_.core.context.ui->hasModal()));
  parts_.menus.itemKeeperScreen.press(input);
  parts_.menus.discardScreen.press(input);
  parts_.menus.shopScreen.press(input);
  parts_.menus.jukeboxScreen.press(input);
  parts_.venues.scheduleScreen.press(input);
  parts_.venues.tradeScreen.press(input);
  parts_.core.composition.session().birdTransport().press(input);
  parts_.venues.cardShopScreen.press(input);
  parts_.venues.meritShopScreen.press(input);
  parts_.field.fieldItemsScreen.press(input);
}

void PlayInputs::pressPartnerMenu(const input::InputState& input) {
  parts_.hud.partnerMenu.press(input);
}

void PlayInputs::pressBattle(const input::InputState& input) {
  if (input.wasPressed("extra")) {
    parts_.scenes.battleScreen.pressFinisher();
  }
  if (input.wasPressed("confirm")) {
    parts_.scenes.storyScenes.tournament().pressConfirm();
  }
}

} // namespace dwe::app
